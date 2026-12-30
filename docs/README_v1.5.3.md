# Geo Instant Screen Capture Windows v1.5.3
**Advanced AI Tracking Accuracy, Hybrid Object Recognition, Intelligent Target Recovery & Adaptive Recording Engine Edition**

Developer: Geovanne Navalta · Windows 10/11 x64 · C++20 / Win32

## Upgrade from v1.5.2
1. Close the old app. Extract the new ZIP into a new folder; retain v1.5.2 as a backup.
2. Copy the same two verified ONNX files from your old `face_models` folder into the new project's `face_models` folder. Do **not** copy the old GeoFaceEngine.dll, old EXE, or runtime marker.
3. Run **Reuse_FFmpeg_Dependencies.cmd** to reuse FFmpeg and FFprobe.
4. Run **Build_Face_Engine.cmd**. Existing MSYS2 UCRT64, OpenCV and pkg-config are reused. The script attempts OpenCV 5, then 4, then the generic package and verifies model hashes and DLL runtime. No dependency download is needed if all are installed. If dependencies/models are missing, use the original opt-in **Install_Face_Tracking.cmd**. The DLL smoke test now additionally exercises synthetic object movement, loss, global recovery, two targets and profile roundtrip.
5. Run **Build_and_Run.cmd**. The main executable has no mandatory OpenCV dependency; standard Rectangle/desktop recording is still independently usable. If the DLL build fails, do not copy an older DLL: send `logs/face_engine_build.log`.
6. Run **test.bat** for Windows regression tests. The package contains source, not precompiled EXE/DLL, models, or FFmpeg binaries. See **TEST_REPORT.md** for actual validation, and **FACE_TRACKING.md** for operating instructions.

## What's new
1. Adjustable face detection confidence, cosine similarity, minimum face size, interval, maximum inference dimension, lost tolerance and confirmation delay; Performance/Balanced/High accuracy presets.
2. Reacquisition searches for the selected target after loss.
3. Model-free custom object tracking uses multi-scale visual template matching, motion prediction and anchor checks. Drag a box around the desired object. No YOLO weights or semantic class detector are included.
4. Optional live diagnostics (target count, score, confidence, scan latency, OpenCL/CPU path, scene cuts). Outside the recording rectangle when possible; otherwise main status and periodic log.
5. Up to six reference embeddings per selected face, learned only from high-scoring appearances.
6. Short occlusion recovery with a strict visual match and bounded grace; completely absent/unverified frames pause unless pre-buffer is explicitly requested.
7. Optional 0–10 s pre-recording buffer (RAM capped at 96 MiB per session; actual available seconds may be lower).
8. Duration: original automatic, active accepted video time, elapsed session time, manual stop (30-minute safety cap).
9. Smart crop centers the union of matched targets, preserves output aspect ratio and dimensions, smooths the crop and bilinearly resamples. Disabled by default.
10. Up to eight face targets OR eight custom object targets per session; Any/All mode.
11. Adaptive inference size, optional OpenCL template operation with CPU fallback, existing hardware encoder selection. No guarantee of GPU inference or real-time AI FPS.
12. Sample-based scene change sensing resets visual continuity and triggers a fresh search.
13. Local profiles (five face slots and five object slots) with choose/save/load/delete; no uploads.
14. Six audio behaviors: original compact, black+continuous audio, freeze+continuous audio, compact+separate M4A, black+separate M4A, freeze+separate M4A. Duration policy is independently adjustable.

All new controls are under **Face options**. Select **Custom object tracking** to change the main tracking button into **AI Object Tracking**. Normal Rectangle, desktop/window capture, existing quality presets, H.264/HEVC/AV1 enhancement when supported, annotation and cursor controls, clipboard/base64 exports and original audio functionality remain available. Legacy brush code remains internal as in v1.5.2.

**Important:** Working C++ source integration is provided; Windows/MSYS2/OpenCV compilation and real live tracking accuracy have not been verified in this Linux preparation environment. Use the Windows build & acceptance procedure before relying on this release.
