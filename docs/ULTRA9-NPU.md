# Ultra9 NPU Fixed-Shape Pipeline

Current local `Heroes IV` inference on the `Ultra9` machine now uses a real `OpenVINO GenAI` `Image2ImagePipeline` with mixed-device routing: `text=GPU`, `denoise=NPU`, `vae=GPU`.

## Active Paths

- source export: `%LOCALAPPDATA%\DefGame\models\ultra9\heroes-iv-safe-pipeline`
- active fixed-shape runtime path: `%LOCALAPPDATA%\DefGame\models\ultra9\heroes-iv-safe-pipeline-npu-static-cfg`

Both paths are directories, not single `.onnx` files.

## Why There Are Two Directories

The raw OpenVINO export loaded on `CPU`, but the `Intel NPU` plugin rejected dynamic dimensions. The current helper now does three extra steps for the active path:

1. reshapes the diffusion pipeline to fixed `640x360`
2. preserves `openvino_tokenizer.xml/bin` and `openvino_detokenizer.xml/bin`
3. rewrites `text_encoder` to batch `2` so the static `UNet` and `OpenVINO GenAI` CFG flow agree

Without that third step, the pipeline initialized but failed at generation time with batch-shape mismatches.

## Active Runtime Contract

- runtime backend: `openvino_genai`
- active provider family: `openvino`
- active device route: `GPU/NPU/GPU` (`text/denoise/vae`)
- active performance hint: `THROUGHPUT`
- active cache dir: `%LOCALAPPDATA%\DefGame\cache\openvino`
- internal input target: `640x360`
- generation mode: `image2image`
- active inference steps: `1`
- active strength: `1.0`
- active guidance scale: `1.01`
- style prompt behavior: `applied`

The `guidance_scale=1.01` value is a compatibility tweak for the current static `sd-turbo` export under `OpenVINO GenAI`. It is not the original model-card default.

## Helper Commands

Status:

```powershell
python D:\DefGame\scripts\openvino_pipeline_helper.py status
```

Export the raw OpenVINO pipeline from the local `sd-turbo` source:

```powershell
python D:\DefGame\scripts\openvino_pipeline_helper.py export --model-id D:\DefGame\sd-turbo-src --task stable-diffusion --output-dir "%LOCALAPPDATA%\DefGame\models\ultra9\heroes-iv-safe-pipeline"
```

Build the fixed-shape NPU-ready path:

```powershell
python D:\DefGame\scripts\openvino_pipeline_helper.py staticize --source-dir "%LOCALAPPDATA%\DefGame\models\ultra9\heroes-iv-safe-pipeline" --output-dir "%LOCALAPPDATA%\DefGame\models\ultra9\heroes-iv-safe-pipeline-npu-static-cfg" --width 640 --height 360 --batch-size 1 --num-images-per-prompt 1
```

Validate real generation on `NPU`:

```powershell
python D:\DefGame\scripts\openvino_pipeline_helper.py validate --pipeline-dir "%LOCALAPPDATA%\DefGame\models\ultra9\heroes-iv-safe-pipeline-npu-static-cfg" --device NPU --text-device GPU --denoise-device NPU --vae-device GPU --smoke-generate --width 640 --height 360 --cache-dir "%LOCALAPPDATA%\DefGame\cache\openvino" --performance-hint THROUGHPUT --num-inference-steps 1 --strength 1.0
```

Run a visible local `NPU` stress/burn pass:

```powershell
python D:\DefGame\scripts\openvino_pipeline_helper.py burn --pipeline-dir "%LOCALAPPDATA%\DefGame\models\ultra9\heroes-iv-safe-pipeline-npu-static-cfg" --device NPU --text-device GPU --denoise-device NPU --vae-device GPU --width 640 --height 360 --cache-dir "%LOCALAPPDATA%\DefGame\cache\openvino" --performance-hint THROUGHPUT --num-inference-steps 1 --strength 1.0 --guidance-scale 1.01 --iterations 20 --report-json D:\DefGame\build\reports\compat\ultra9-mixed-burn-20.json
```

Regenerate live `Heroes IV` evidence:

```powershell
D:\DefGame\build\bin\Debug\defgame_compat_probe.exe --game-id heroes-iv --session-report D:\DefGame\build\reports\compat\heroes-iv-accelerator-session.json --report-json D:\DefGame\build\reports\compat\heroes-iv-accelerator.json
```

## Current Known Results

- helper validation: `NPU ready`
- helper smoke generate: `NPU ready`
- helper burn mode: `NPU ready`
- launcher smoke dump: `effective_accelerator_device=GPU/NPU/GPU`
- runtime synthetic test window: mixed route validated through helper burn
- live `Heroes IV` probe: `backend_kind=openvino_genai`, `accelerator_device=GPU/NPU/GPU`, `runtime_ai_active=true`, `fallback_reason=""`
- burn evidence: `build/reports/compat/ultra9-npu-burn.json`
- live mixed burn evidence: `build/reports/compat/ultra9-mixed-burn-20.json`

## Mixed-Device Experiment

We also tested mixed-device compilation with the current fixed-shape pipeline:

- `text=NPU, denoise=NPU, vae=NPU` -> about `0.372 FPS`, about `2685 ms`
- `text=CPU, denoise=NPU, vae=GPU` -> about `0.481 FPS`, about `2080 ms`
- `text=GPU, denoise=NPU, vae=GPU` -> about `0.624 FPS`, about `1603 ms`
- `text=GPU, denoise=NPU, vae=GPU`, `1` step, `strength=1.0` -> about `0.658 FPS`, about `1520 ms`
- `text=GPU, denoise=NPU, vae=CPU` -> about `0.078 FPS`, about `12810 ms`
- `text=CPU, denoise=NPU, vae=CPU` -> about `0.077 FPS`, about `13055 ms`

This proves two things:

- `NPU+GPU` is better than pure `NPU`
- forcing CPU into the diffusion route is slower than the best `GPU/NPU/GPU` split

## Current Limitation

The `Ultra9` lane is now real, but not yet playable:

- latest live `Heroes IV` report: about `0.507 FPS`
- average latency: about `2060 ms`
- latest live mixed burn report: about `0.675 FPS` and about `1482 ms` average latency over `20` iterations
- best mixed-device experiment so far: about `0.675 FPS`
- first-run startup/compile time on `NPU` can take several minutes before the first frame is written

That means the current `Ultra9` path is good enough for proving local `NPU` inference, but not yet good enough to claim gameplay viability.
