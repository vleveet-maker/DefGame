# Ultra9 NPU Local Inference

Current local `Heroes IV` inference on the `Ultra9` machine is configured as `NPU`-first through `OpenVINO`.

## Expected Model Path

- `%LOCALAPPDATA%\DefGame\models\ultra9\heroes-iv-safe.onnx`

## Runtime Contract

- One input tensor and one output tensor
- Tensor layout: `NCHW`
- Element type: `float32`
- Batch: `1`
- Channels: `3`
- Current safe resolution: `640x360`
- Expected input shape: `1 x 3 x 360 x 640`
- Expected output shape: `1 x 3 x 360 x 640`
- Value range: normalized image data in `0..1`

## Current Behavior

- Backend intent: `OpenVINO` on `NPU`
- If `NPU` init fails and the model exists, DefGame may fall back to `CPU` because `allow_cpu_fallback=true`
- If the model file is missing, DefGame falls back to `bypass`
- On the current `Ultra9` lane, the free-form style prompt is recorded in session/report data but is not applied to image transformation yet

## What The Model Should Be

- A small image-to-image ONNX model, not a text-only or latent-only checkpoint
- Static input size matching the configured profile, unless the export safely supports the exact runtime shape above
- Ops compatible with `OpenVINO` on the local Intel stack
- Fast enough to be useful on `Ultra9`; this lane is for functional validation first, quality second

## Quick Validation

After placing the model at the expected path, re-run:

```powershell
D:\DefGame\build\Debug\defgame_compat_probe.exe --game-id heroes-iv --session-report D:\DefGame\build\reports\compat\heroes-iv-accelerator-session.json --report-json D:\DefGame\build\reports\compat\heroes-iv-accelerator.json
```

Good signs in the resulting JSON:

- `runtime_report_found = true`
- `backend_kind = openvino`
- `runtime_ai_active = true`
- `runtime_fallback_reason` empty or absent
- `accelerator_device` shows a real device path instead of `none`
