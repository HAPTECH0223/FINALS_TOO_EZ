# main_ai — Build from Source

## Prerequisites

| Requirement | Version | Download |
|---|---|---|
| Windows 10/11 | 64-bit | — |
| Visual Studio 2022 | Community or higher | [visualstudio.microsoft.com](https://visualstudio.microsoft.com/) |
| NVIDIA GPU Driver | Recent | [nvidia.com/drivers](https://www.nvidia.com/drivers) |
| CUDA Toolkit | 12.x | [developer.nvidia.com/cuda-downloads](https://developer.nvidia.com/cuda-downloads) |
| ONNX Runtime GPU | 1.23.x | [github.com/microsoft/onnxruntime/releases](https://github.com/microsoft/onnxruntime/releases) |
| cuDNN | 9.x | pip (see below) or [developer.nvidia.com/cudnn](https://developer.nvidia.com/cudnn) |

Visual Studio must include the **"Desktop development with C++"** workload.

## Source files

```
folder/
  main.cpp          ← main source (recoil + aim assist)
  build.bat         ← MSVC build script
  config.json       ← runtime settings
  DD.dll            ← mouse driver (ship with binary)
  cfg/
    10kTheFinals.onnx   ← YOLO model
    AKM.txt             ← weapon patterns
    FCAR.txt
    M11.txt
    XP54.txt
```

## Step 1 — Install ONNX Runtime C++ SDK

Download the **GPU** package from the releases page:

```
onnxruntime-win-x64-gpu-1.23.2.zip
```

Extract it and place it at `C:\onnxruntime` (or any path — just update `build.bat`):

```
C:\onnxruntime\
  include\
    onnxruntime_cxx_api.h
    ...
  lib\
    onnxruntime.lib
    onnxruntime.dll
    onnxruntime_providers_cuda.dll
    onnxruntime_providers_shared.dll
    onnxruntime_providers_tensorrt.dll
```

## Step 2 — Install cuDNN 9

ONNX Runtime 1.23 requires cuDNN 9. The easiest way is via pip:

```
pip install nvidia-cudnn-cu12
```

This installs `cudnn64_9.dll` and its sub-libraries into your Python `site-packages/nvidia/cudnn/bin/`.

Alternatively, download cuDNN 9 from NVIDIA's site and extract to your CUDA toolkit directory.

## Step 3 — Edit build.bat paths

Open `build.bat` and verify these paths match your system:

```bat
set "MSVC=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\MSVC\14.44.35207"
set "SDK=C:\Program Files (x86)\Windows Kits\10"
set "SDKVER=10.0.26100.0"
set "ORT=C:\onnxruntime"
```

To find your exact MSVC version:

```
dir "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\MSVC\"
```

To find your SDK version:

```
dir "C:\Program Files (x86)\Windows Kits\10\Include\"
```

## Step 4 — Build

Open a **Developer Command Prompt for VS 2022** (or any terminal) and run:

```
cd path\to\folder
build.bat
```

Expected output:

```
main.cpp
Build OK
```

This produces `main_ai.exe`.

## Step 5 — Place runtime DLLs

Copy these DLLs into the same folder as `main_ai.exe`:

**From ONNX Runtime** (`C:\onnxruntime\lib\`):
- `onnxruntime.dll`
- `onnxruntime_providers_shared.dll`
- `onnxruntime_providers_cuda.dll`

**From CUDA Toolkit** (`C:\Program Files\NVIDIA GPU Computing Toolkit\CUDA\v12.x\bin\`):
- `cudart64_12.dll`
- `cublas64_12.dll`
- `cublasLt64_12.dll`
- `cufft64_11.dll`
- `curand64_10.dll`
- `cusolver64_11.dll`
- `cusparse64_12.dll`

**From cuDNN 9** (pip: `site-packages\nvidia\cudnn\bin\` or NVIDIA download):
- `cudnn64_9.dll`
- `cudnn_adv64_9.dll`
- `cudnn_cnn64_9.dll`
- `cudnn_engines_precompiled64_9.dll`
- `cudnn_engines_runtime_compiled64_9.dll`
- `cudnn_graph64_9.dll`
- `cudnn_heuristic64_9.dll`
- `cudnn_ops64_9.dll`

Also make sure `DD.dll` and the `cfg/` folder are alongside `main_ai.exe`.

## Step 6 — Configure

Edit `config.json`:

```json
{
  "sensitivity": 33.00,
  "aim_sens": 0.2,
  "aim_fov": 320,
  "aim_ydiff": 13,
  "aim_conf": 0.5,
  "aim_boxsize": 640,
  "aim_model": "./cfg/10kTheFinals.onnx"
}
```

| Key | Description | Default |
|---|---|---|
| `sensitivity` | In-game sensitivity (used for recoil scaling) | — |
| `aim_sens` | Aim assist move multiplier (lower = smoother) | 0.2 |
| `aim_fov` | Detection FOV in pixels (centered) | 320 |
| `aim_ydiff` | Pixels to offset aim upward (toward head) | 13 |
| `aim_conf` | Minimum detection confidence (0.0–1.0) | 0.5 |
| `aim_boxsize` | Screen capture region size | 640 |
| `aim_model` | Path to ONNX model | ./cfg/10kTheFinals.onnx |

## Step 7 — Run

```
main_ai.exe AKM.txt
```

Expected startup output:

```
DD.dll loaded
aim config: sens=0.20 fov=320 ydiff=13 conf=0.50 box=640 model=./cfg/10kTheFinals.onnx
loaded 30 steps from AKM.txt (sensitivity=33.00, yaw=0.033330, interval=75ms)
DXGI init ok (capture 640x640 at ...)
CUDA provider added
ONNX loaded: ./cfg/10kTheFinals.onnx (in=images, out=output0)
aim thread started
ready
```

### Controls

| Input | Action |
|---|---|
| Hold RButton | Aim assist only |
| Hold RButton + LButton | Aim assist + recoil control |
| Ctrl+C | Shutdown |

## Troubleshooting

**"CUDA not available, using CPU"** — Missing cuDNN 9 or CUDA runtime DLLs. Copy them next to `main_ai.exe` (see Step 5).

**"TensorRT not available, skipping"** — Normal unless you have the TensorRT SDK installed. CUDA provider is sufficient.

**"D3D11CreateDevice failed"** — No GPU or outdated driver. Update your NVIDIA driver.

**"DuplicateOutput failed"** — Another app is using Desktop Duplication, or you're on a Remote Desktop session. Close screen recorders and run locally.

**"ONNX session failed"** — Model file not found. Check that `aim_model` path in `config.json` is correct.
