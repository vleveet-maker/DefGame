import argparse
import json
import sys
from pathlib import Path
from time import perf_counter

import numpy as np
import openvino as ov
import openvino_genai


DEFAULT_PROMPT = "preserve original game art, cleaner textures, readable ui, natural remaster"
DEFAULT_NUM_INFERENCE_STEPS = 2
DEFAULT_STRENGTH = 0.5
DEFAULT_GUIDANCE_SCALE = 1.01


def emit(payload: dict) -> None:
    sys.stdout.write(json.dumps(payload, ensure_ascii=False) + "\n")
    sys.stdout.flush()


def load_pipeline(
    pipeline_dir: Path,
    device: str,
    text_device: str,
    denoise_device: str,
    vae_device: str,
    cache_dir: str,
    performance_hint: str,
    num_inference_steps: int,
    strength: float,
    guidance_scale: float,
):
    pipe = openvino_genai.Image2ImagePipeline(str(pipeline_dir))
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
    config = pipe.get_generation_config()
    config.guidance_scale = guidance_scale
    config.num_images_per_prompt = 1
    config.num_inference_steps = max(1, num_inference_steps)
    config.strength = max(0.0, strength)
    config.rng_seed = 42
    pipe.set_generation_config(config)
    return pipe


def run_process(pipe, request: dict, num_inference_steps: int, strength: float, guidance_scale: float) -> dict:
    width = int(request["width"])
    height = int(request["height"])
    input_path = Path(request["input_path"])
    output_path = Path(request["output_path"])
    prompt = request.get("prompt") or DEFAULT_PROMPT

    raw = np.fromfile(input_path, dtype=np.uint8)
    expected = width * height * 4
    if raw.size != expected:
        raise RuntimeError("openvino_genai_input_size_mismatch")

    bgra = raw.reshape((height, width, 4))
    bgr = np.ascontiguousarray(bgra[:, :, :3])
    tensor = ov.Tensor(bgr[np.newaxis, ...])

    output = pipe.generate(
        prompt,
        tensor,
        guidance_scale=guidance_scale,
        num_inference_steps=max(1, num_inference_steps),
        strength=max(0.0, strength),
        rng_seed=42,
    )

    array = np.asarray(output.data)
    if array.ndim == 4:
        array = array[0]
    if array.ndim != 3 or array.shape[2] < 3:
        raise RuntimeError("openvino_genai_output_shape_invalid")

    if array.dtype != np.uint8:
        if np.issubdtype(array.dtype, np.floating):
            array = np.clip(array * 255.0, 0.0, 255.0).astype(np.uint8)
        else:
            array = np.clip(array, 0, 255).astype(np.uint8)

    output_path.parent.mkdir(parents=True, exist_ok=True)
    bgra_out = np.empty((array.shape[0], array.shape[1], 4), dtype=np.uint8)
    bgra_out[:, :, :3] = array[:, :, :3]
    bgra_out[:, :, 3] = 255
    bgra_out.tofile(output_path)

    return {
        "status": "ok",
        "width": int(array.shape[1]),
        "height": int(array.shape[0]),
    }


def build_tensor(width: int, height: int) -> ov.Tensor:
    image = np.zeros((height, width, 3), dtype=np.uint8)
    image[:, :, 0] = 64
    image[:, :, 1] = 96
    image[:, :, 2] = 128
    return ov.Tensor(image[np.newaxis, ...])


def run_burn(pipe, width: int, height: int, prompt: str, iterations: int) -> dict:
    tensor = build_tensor(width, height)
    completed = 0
    latencies_ms = []
    total_start = perf_counter()
    for _ in range(max(1, iterations)):
        frame_start = perf_counter()
        output = pipe.generate(
            prompt or DEFAULT_PROMPT,
            tensor,
            guidance_scale=pipe.get_generation_config().guidance_scale,
            num_inference_steps=pipe.get_generation_config().num_inference_steps,
            strength=pipe.get_generation_config().strength,
            rng_seed=42,
        )
        _ = np.asarray(getattr(output, "data", output))
        latencies_ms.append((perf_counter() - frame_start) * 1000.0)
        completed += 1

    total_seconds = max(perf_counter() - total_start, 1e-6)
    fps = completed / total_seconds
    return {
        "status": "ready",
        "iterations": completed,
        "seconds": total_seconds,
        "fps_avg": fps,
        "latency_ms_avg": sum(latencies_ms) / max(1, len(latencies_ms)),
        "latency_ms_max": max(latencies_ms) if latencies_ms else 0.0,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--mode", default="server")
    parser.add_argument("--pipeline-dir", required=True)
    parser.add_argument("--device", default="CPU")
    parser.add_argument("--text-device", default="")
    parser.add_argument("--denoise-device", default="")
    parser.add_argument("--vae-device", default="")
    parser.add_argument("--cache-dir", default="")
    parser.add_argument("--performance-hint", default="")
    parser.add_argument("--num-inference-steps", type=int, default=DEFAULT_NUM_INFERENCE_STEPS)
    parser.add_argument("--strength", type=float, default=DEFAULT_STRENGTH)
    parser.add_argument("--guidance-scale", type=float, default=DEFAULT_GUIDANCE_SCALE)
    parser.add_argument("--burn-iterations", type=int, default=0)
    args = parser.parse_args()

    pipeline_dir = Path(args.pipeline_dir)
    if not pipeline_dir.exists():
        emit({"status": "error", "error": "pipeline_dir_missing"})
        return 1
    if not pipeline_dir.is_dir():
        emit({"status": "error", "error": "pipeline_dir_not_directory"})
        return 1

    try:
        pipe = load_pipeline(
            pipeline_dir,
            args.device,
            args.text_device,
            args.denoise_device,
            args.vae_device,
            args.cache_dir,
            args.performance_hint,
            args.num_inference_steps,
            args.strength,
            args.guidance_scale,
        )
    except Exception as exc:  # noqa: BLE001
        emit({"status": "error", "error": f"openvino_genai_pipeline_init_failed:{exc}"})
        return 1

    emit({"status": "ready"})

    if args.mode == "burn":
        try:
            burn_result = run_burn(
                pipe,
                width=640,
                height=360,
                prompt=DEFAULT_PROMPT,
                iterations=max(1, args.burn_iterations),
            )
            emit(burn_result)
            return 0
        except Exception as exc:  # noqa: BLE001
            emit({"status": "error", "error": f"openvino_genai_burn_failed:{exc}"})
            return 1

    for line in sys.stdin:
        line = line.strip()
        if not line:
            continue
        try:
            request = json.loads(line)
        except Exception as exc:  # noqa: BLE001
            emit({"status": "error", "error": f"openvino_genai_request_invalid:{exc}"})
            continue

        command = request.get("cmd", "")
        if command == "shutdown":
            emit({"status": "bye"})
            return 0
        if command != "process":
            emit({"status": "error", "error": "openvino_genai_unknown_command"})
            continue

        try:
            emit(run_process(pipe, request, args.num_inference_steps, args.strength, args.guidance_scale))
        except Exception as exc:  # noqa: BLE001
            emit({"status": "error", "error": f"openvino_genai_generate_failed:{exc}"})

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
