import argparse
import gc
import importlib.util
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

DEFAULT_PIPELINE_DIR = Path(
    os.environ.get(
        "LOCALAPPDATA",
        str(Path.home() / "AppData" / "Local"),
    )
) / "DefGame" / "models" / "ultra9" / "heroes-iv-safe-pipeline"
DEFAULT_STATIC_PIPELINE_DIR = Path(
    os.environ.get(
        "LOCALAPPDATA",
        str(Path.home() / "AppData" / "Local"),
    )
) / "DefGame" / "models" / "ultra9" / "heroes-iv-safe-pipeline-npu-static-cfg"
DEFAULT_MODEL_ID = "stabilityai/sd-turbo"
DEFAULT_DEVICE = "NPU"
DEFAULT_PROMPT = "preserve original game art, cleaner textures, readable ui, natural remaster"
DEFAULT_NUM_INFERENCE_STEPS = 2
DEFAULT_STRENGTH = 0.5
DEFAULT_GUIDANCE_SCALE = 1.01


def compile_image2image_pipeline(
    pipe,
    device: str,
    text_device: str,
    denoise_device: str,
    vae_device: str,
    cache_dir: str,
    performance_hint: str,
) -> None:
    compile_kwargs = {}
    if cache_dir:
        compile_kwargs["CACHE_DIR"] = cache_dir
    if performance_hint:
        compile_kwargs["PERFORMANCE_HINT"] = performance_hint
    if text_device or denoise_device or vae_device:
        pipe.compile(
            text_device or device,
            denoise_device or device,
            vae_device or device,
            **compile_kwargs,
        )
    else:
        pipe.compile(device, **compile_kwargs)


def module_available(name: str) -> bool:
    try:
        return importlib.util.find_spec(name) is not None
    except ModuleNotFoundError:
        return False


def normalize_path(path: Path) -> Path:
    return path.expanduser().resolve()


def gather_status(pipeline_dir: Path) -> dict:
    pipeline_dir = normalize_path(pipeline_dir)
    status = {
        "pipeline_dir": str(pipeline_dir),
        "exists": pipeline_dir.exists(),
        "is_dir": pipeline_dir.is_dir(),
        "openvino_installed": module_available("openvino"),
        "openvino_genai_installed": module_available("openvino_genai"),
        "numpy_installed": module_available("numpy"),
        "optimum_installed": module_available("optimum"),
        "optimum_cli_on_path": shutil.which("optimum-cli") is not None,
    }
    if pipeline_dir.exists() and pipeline_dir.is_dir():
        status["entries"] = sorted(child.name for child in pipeline_dir.iterdir())
        expected_components = [
            "scheduler",
            "text_encoder",
            "unet",
            "vae_decoder",
        ]
        status["missing_components"] = [name for name in expected_components if not (pipeline_dir / name).exists()]
    else:
        status["entries"] = []
        status["missing_components"] = ["scheduler", "text_encoder", "unet", "vae_decoder"]
    return status


def print_status(status: dict) -> int:
    print(json.dumps(status, indent=2, ensure_ascii=False))
    return 0


def export_pipeline(model_id: str, output_dir: Path, task: str, weight_format: str, trust_remote_code: bool) -> int:
    output_dir = normalize_path(output_dir)
    output_dir.parent.mkdir(parents=True, exist_ok=True)

    optimum_cli = shutil.which("optimum-cli")
    if optimum_cli is None:
        print(
            "optimum-cli is not installed. Install Optimum Intel first, for example:\n"
            "  python -m pip install optimum-intel[openvino] diffusers transformers huggingface_hub",
            file=sys.stderr,
        )
        return 2

    command = [
        optimum_cli,
        "export",
        "openvino",
        "--model",
        model_id,
        "--task",
        task,
        "--weight-format",
        weight_format,
        str(output_dir),
    ]
    if trust_remote_code:
        command.insert(-1, "--trust-remote-code")

    print("Running:", " ".join(command))
    completed = subprocess.run(command, check=False)
    return completed.returncode


def staticize_pipeline(
    source_dir: Path,
    output_dir: Path,
    width: int,
    height: int,
    batch_size: int,
    num_images_per_prompt: int,
) -> int:
    source_dir = normalize_path(source_dir)
    output_dir = normalize_path(output_dir)

    status = gather_status(source_dir)
    if not status["exists"]:
        print(json.dumps({"status": "error", "error": "pipeline_dir_missing", **status}, indent=2, ensure_ascii=False))
        return 2
    if not status["is_dir"]:
        print(json.dumps({"status": "error", "error": "pipeline_dir_not_directory", **status}, indent=2, ensure_ascii=False))
        return 2
    if not module_available("optimum") or not module_available("openvino"):
        print(
            json.dumps(
                {
                    "status": "error",
                    "error": "python_dependencies_missing",
                    **status,
                },
                indent=2,
                ensure_ascii=False,
            )
        )
        return 2

    from optimum.intel import OVStableDiffusionImg2ImgPipeline
    import openvino as ov

    def copy_openvino_tokenizer_artifacts() -> None:
        for tokenizer_name in ("tokenizer", "tokenizer_2", "tokenizer_3"):
            source_tokenizer_dir = source_dir / tokenizer_name
            output_tokenizer_dir = output_dir / tokenizer_name
            if not source_tokenizer_dir.is_dir():
                continue

            output_tokenizer_dir.mkdir(parents=True, exist_ok=True)
            for artifact_name in (
                "openvino_tokenizer.xml",
                "openvino_tokenizer.bin",
                "openvino_detokenizer.xml",
                "openvino_detokenizer.bin",
            ):
                source_artifact = source_tokenizer_dir / artifact_name
                if source_artifact.exists():
                    shutil.copy2(source_artifact, output_tokenizer_dir / artifact_name)

    def reshape_text_encoder_for_cfg() -> None:
        text_encoder_dir = output_dir / "text_encoder"
        model_xml = text_encoder_dir / "openvino_model.xml"
        model_bin = text_encoder_dir / "openvino_model.bin"
        if not model_xml.exists() or not model_bin.exists():
            return

        model = ov.Core().read_model(str(model_xml))
        model.reshape({"input_ids": ov.PartialShape([2, 77])})
        reshaped_xml = text_encoder_dir / "reshaped.xml"
        reshaped_bin = text_encoder_dir / "reshaped.bin"
        ov.serialize(model, reshaped_xml.as_posix(), reshaped_bin.as_posix())
        del model
        gc.collect()
        if model_xml.exists():
            os.remove(model_xml)
        if model_bin.exists():
            os.remove(model_bin)
        os.replace(reshaped_xml, model_xml)
        os.replace(reshaped_bin, model_bin)

    try:
        pipe = OVStableDiffusionImg2ImgPipeline.from_pretrained(source_dir, compile=False)
        pipe.reshape(
            batch_size=max(1, batch_size),
            height=height,
            width=width,
            num_images_per_prompt=max(1, num_images_per_prompt),
        )
        output_dir.parent.mkdir(parents=True, exist_ok=True)
        pipe.save_pretrained(output_dir)
        copy_openvino_tokenizer_artifacts()
        del pipe
        gc.collect()
        reshape_text_encoder_for_cfg()
    except Exception as exc:  # noqa: BLE001
        print(
            json.dumps(
                {
                    "status": "error",
                    "error": f"staticize_failed:{exc}",
                    "source_dir": str(source_dir),
                    "output_dir": str(output_dir),
                    "width": width,
                    "height": height,
                    "batch_size": batch_size,
                    "num_images_per_prompt": num_images_per_prompt,
                },
                indent=2,
                ensure_ascii=False,
            )
        )
        return 3

    print(
        json.dumps(
            {
                "status": "ready",
                "source_dir": str(source_dir),
                "output_dir": str(output_dir),
                "width": width,
                "height": height,
                "batch_size": batch_size,
                "num_images_per_prompt": num_images_per_prompt,
            },
            indent=2,
            ensure_ascii=False,
        )
    )
    return 0


def validate_pipeline(
    pipeline_dir: Path,
    device: str,
    text_device: str,
    denoise_device: str,
    vae_device: str,
    smoke_generate: bool,
    width: int,
    height: int,
    prompt: str,
    cache_dir: str,
    performance_hint: str,
    num_inference_steps: int,
    strength: float,
    guidance_scale: float,
) -> int:
    pipeline_dir = normalize_path(pipeline_dir)
    status = gather_status(pipeline_dir)
    if not status["exists"]:
        print(json.dumps({"status": "error", "error": "pipeline_dir_missing", **status}, indent=2, ensure_ascii=False))
        return 2
    if not status["is_dir"]:
        print(json.dumps({"status": "error", "error": "pipeline_dir_not_directory", **status}, indent=2, ensure_ascii=False))
        return 2
    if not module_available("openvino_genai") or not module_available("openvino") or not module_available("numpy"):
        print(
            json.dumps(
                {
                    "status": "error",
                    "error": "python_dependencies_missing",
                    **status,
                },
                indent=2,
                ensure_ascii=False,
            )
        )
        return 2

    import numpy as np
    import openvino as ov
    import openvino_genai

    try:
        pipe = openvino_genai.Image2ImagePipeline(str(pipeline_dir))
        compile_image2image_pipeline(
            pipe,
            device,
            text_device,
            denoise_device,
            vae_device,
            cache_dir,
            performance_hint,
        )
        config = pipe.get_generation_config()
        config.guidance_scale = guidance_scale
        config.num_images_per_prompt = 1
        config.num_inference_steps = max(1, num_inference_steps)
        config.strength = max(0.0, strength)
        config.rng_seed = 42
        pipe.set_generation_config(config)
    except Exception as exc:  # noqa: BLE001
        print(
            json.dumps(
                {
                    "status": "error",
                    "error": f"pipeline_init_failed:{exc}",
                    **status,
                },
                indent=2,
                ensure_ascii=False,
            )
        )
        return 3

    result = {
        "status": "ready",
        "device": device,
        "text_device": text_device or device,
        "denoise_device": denoise_device or device,
        "vae_device": vae_device or device,
        **status,
    }

    if smoke_generate:
        image = np.zeros((height, width, 3), dtype=np.uint8)
        image[:, :, 0] = 64
        image[:, :, 1] = 96
        image[:, :, 2] = 128
        tensor = ov.Tensor(image[np.newaxis, ...])
        try:
            output = pipe.generate(
                prompt or DEFAULT_PROMPT,
                tensor,
                guidance_scale=guidance_scale,
                num_inference_steps=max(1, num_inference_steps),
                strength=max(0.0, strength),
                rng_seed=42,
            )
            array = getattr(output, "data", output)
            shape = list(getattr(array, "shape", []))
            result["smoke_generate"] = "ok"
            result["output_shape"] = shape
            result["num_inference_steps"] = max(1, num_inference_steps)
            result["strength"] = max(0.0, strength)
            result["guidance_scale"] = guidance_scale
        except Exception as exc:  # noqa: BLE001
            result["status"] = "error"
            result["error"] = f"smoke_generate_failed:{exc}"
            print(json.dumps(result, indent=2, ensure_ascii=False))
            return 4

    print(json.dumps(result, indent=2, ensure_ascii=False))
    return 0


def burn_pipeline(
    pipeline_dir: Path,
    device: str,
    text_device: str,
    denoise_device: str,
    vae_device: str,
    width: int,
    height: int,
    prompt: str,
    cache_dir: str,
    performance_hint: str,
    num_inference_steps: int,
    strength: float,
    guidance_scale: float,
    iterations: int,
    report_json: Path | None,
) -> int:
    pipeline_dir = normalize_path(pipeline_dir)
    status = gather_status(pipeline_dir)
    if not status["exists"]:
        print(json.dumps({"status": "error", "error": "pipeline_dir_missing", **status}, indent=2, ensure_ascii=False))
        return 2
    if not status["is_dir"]:
        print(json.dumps({"status": "error", "error": "pipeline_dir_not_directory", **status}, indent=2, ensure_ascii=False))
        return 2
    if not module_available("numpy") or not module_available("openvino_genai") or not module_available("openvino"):
        print(json.dumps({"status": "error", "error": "python_dependencies_missing", **status}, indent=2, ensure_ascii=False))
        return 2

    import time
    import numpy as np
    import openvino as ov
    import openvino_genai

    try:
        pipe = openvino_genai.Image2ImagePipeline(str(pipeline_dir))
        compile_image2image_pipeline(
            pipe,
            device,
            text_device,
            denoise_device,
            vae_device,
            cache_dir,
            performance_hint,
        )
        config = pipe.get_generation_config()
        config.guidance_scale = guidance_scale
        config.num_images_per_prompt = 1
        config.num_inference_steps = max(1, num_inference_steps)
        config.strength = max(0.0, strength)
        config.rng_seed = 42
        pipe.set_generation_config(config)
    except Exception as exc:  # noqa: BLE001
        print(json.dumps({"status": "error", "error": f"pipeline_init_failed:{exc}", **status}, indent=2, ensure_ascii=False))
        return 3

    image = np.zeros((height, width, 3), dtype=np.uint8)
    image[:, :, 0] = 64
    image[:, :, 1] = 96
    image[:, :, 2] = 128
    tensor = ov.Tensor(image[np.newaxis, ...])
    latencies_ms: list[float] = []
    overall_start = time.perf_counter()
    for _ in range(max(1, iterations)):
        frame_start = time.perf_counter()
        output = pipe.generate(
            prompt or DEFAULT_PROMPT,
            tensor,
            guidance_scale=guidance_scale,
            num_inference_steps=max(1, num_inference_steps),
            strength=max(0.0, strength),
            rng_seed=42,
        )
        _ = np.asarray(getattr(output, "data", output))
        latencies_ms.append((time.perf_counter() - frame_start) * 1000.0)

    total_seconds = max(time.perf_counter() - overall_start, 1e-6)
    result = {
        "status": "ready",
        "device": device,
        "text_device": text_device or device,
        "denoise_device": denoise_device or device,
        "vae_device": vae_device or device,
        "pipeline_dir": str(pipeline_dir),
        "iterations": len(latencies_ms),
        "seconds": total_seconds,
        "fps_avg": len(latencies_ms) / total_seconds,
        "latency_ms_avg": sum(latencies_ms) / max(1, len(latencies_ms)),
        "latency_ms_max": max(latencies_ms) if latencies_ms else 0.0,
        "num_inference_steps": max(1, num_inference_steps),
        "strength": max(0.0, strength),
        "guidance_scale": guidance_scale,
        "performance_hint": performance_hint,
        "cache_dir": cache_dir,
    }
    if report_json is not None:
        report_json.parent.mkdir(parents=True, exist_ok=True)
        report_json.write_text(json.dumps(result, indent=2, ensure_ascii=False), encoding="utf-8")
    print(json.dumps(result, indent=2, ensure_ascii=False))
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="DefGame Ultra9 OpenVINO pipeline helper")
    subparsers = parser.add_subparsers(dest="command", required=True)

    status_parser = subparsers.add_parser("status", help="Show pipeline readiness and local dependency status")
    status_parser.add_argument("--pipeline-dir", default=str(DEFAULT_PIPELINE_DIR))

    export_parser = subparsers.add_parser("export", help="Export a Hugging Face diffusion pipeline to OpenVINO")
    export_parser.add_argument("--model-id", default=DEFAULT_MODEL_ID)
    export_parser.add_argument("--output-dir", default=str(DEFAULT_PIPELINE_DIR))
    export_parser.add_argument("--task", default="stable-diffusion")
    export_parser.add_argument("--weight-format", default="fp16")
    export_parser.add_argument("--trust-remote-code", action="store_true")

    staticize_parser = subparsers.add_parser(
        "staticize",
        help="Reshape an exported OpenVINO diffusion pipeline to fixed dimensions for Intel NPU",
    )
    staticize_parser.add_argument("--source-dir", default=str(DEFAULT_PIPELINE_DIR))
    staticize_parser.add_argument("--output-dir", default=str(DEFAULT_STATIC_PIPELINE_DIR))
    staticize_parser.add_argument("--width", type=int, default=640)
    staticize_parser.add_argument("--height", type=int, default=360)
    staticize_parser.add_argument("--batch-size", type=int, default=1)
    staticize_parser.add_argument("--num-images-per-prompt", type=int, default=1)

    validate_parser = subparsers.add_parser("validate", help="Load and optionally smoke-run an exported pipeline")
    validate_parser.add_argument("--pipeline-dir", default=str(DEFAULT_PIPELINE_DIR))
    validate_parser.add_argument("--device", default=DEFAULT_DEVICE)
    validate_parser.add_argument("--text-device", default="")
    validate_parser.add_argument("--denoise-device", default="")
    validate_parser.add_argument("--vae-device", default="")
    validate_parser.add_argument("--smoke-generate", action="store_true")
    validate_parser.add_argument("--width", type=int, default=640)
    validate_parser.add_argument("--height", type=int, default=360)
    validate_parser.add_argument("--prompt", default=DEFAULT_PROMPT)
    validate_parser.add_argument("--cache-dir", default="")
    validate_parser.add_argument("--performance-hint", default="")
    validate_parser.add_argument("--num-inference-steps", type=int, default=DEFAULT_NUM_INFERENCE_STEPS)
    validate_parser.add_argument("--strength", type=float, default=DEFAULT_STRENGTH)
    validate_parser.add_argument("--guidance-scale", type=float, default=DEFAULT_GUIDANCE_SCALE)

    burn_parser = subparsers.add_parser("burn", help="Run repeated local generations to visibly load the accelerator")
    burn_parser.add_argument("--pipeline-dir", default=str(DEFAULT_STATIC_PIPELINE_DIR))
    burn_parser.add_argument("--device", default=DEFAULT_DEVICE)
    burn_parser.add_argument("--text-device", default="")
    burn_parser.add_argument("--denoise-device", default="")
    burn_parser.add_argument("--vae-device", default="")
    burn_parser.add_argument("--width", type=int, default=640)
    burn_parser.add_argument("--height", type=int, default=360)
    burn_parser.add_argument("--prompt", default=DEFAULT_PROMPT)
    burn_parser.add_argument("--cache-dir", default="")
    burn_parser.add_argument("--performance-hint", default="THROUGHPUT")
    burn_parser.add_argument("--num-inference-steps", type=int, default=DEFAULT_NUM_INFERENCE_STEPS)
    burn_parser.add_argument("--strength", type=float, default=DEFAULT_STRENGTH)
    burn_parser.add_argument("--guidance-scale", type=float, default=DEFAULT_GUIDANCE_SCALE)
    burn_parser.add_argument("--iterations", type=int, default=4)
    burn_parser.add_argument("--report-json", default="")

    args = parser.parse_args()

    if args.command == "status":
        return print_status(gather_status(Path(args.pipeline_dir)))
    if args.command == "export":
        return export_pipeline(
            model_id=args.model_id,
            output_dir=Path(args.output_dir),
            task=args.task,
            weight_format=args.weight_format,
            trust_remote_code=args.trust_remote_code,
        )
    if args.command == "staticize":
        return staticize_pipeline(
            source_dir=Path(args.source_dir),
            output_dir=Path(args.output_dir),
            width=args.width,
            height=args.height,
            batch_size=args.batch_size,
            num_images_per_prompt=args.num_images_per_prompt,
        )
    if args.command == "validate":
        return validate_pipeline(
            pipeline_dir=Path(args.pipeline_dir),
            device=args.device,
            text_device=args.text_device,
            denoise_device=args.denoise_device,
            vae_device=args.vae_device,
            smoke_generate=args.smoke_generate,
            width=args.width,
            height=args.height,
            prompt=args.prompt,
            cache_dir=args.cache_dir,
            performance_hint=args.performance_hint,
            num_inference_steps=args.num_inference_steps,
            strength=args.strength,
            guidance_scale=args.guidance_scale,
        )
    if args.command == "burn":
        return burn_pipeline(
            pipeline_dir=Path(args.pipeline_dir),
            device=args.device,
            text_device=args.text_device,
            denoise_device=args.denoise_device,
            vae_device=args.vae_device,
            width=args.width,
            height=args.height,
            prompt=args.prompt,
            cache_dir=args.cache_dir,
            performance_hint=args.performance_hint,
            num_inference_steps=args.num_inference_steps,
            strength=args.strength,
            guidance_scale=args.guidance_scale,
            iterations=args.iterations,
            report_json=Path(args.report_json) if args.report_json else None,
        )

    return 1


if __name__ == "__main__":
    raise SystemExit(main())
