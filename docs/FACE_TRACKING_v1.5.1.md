# Face Tracking v1.5.1 — operational guide

## 1. Dependency setup (one time)
Required: Windows 10/11 x64, MSYS2 UCRT64 g++ (C:\msys64 or D:\msys64), FFmpeg/FFprobe, OpenCV 5.x or compatible 4.x with FaceDetectorYN and FaceRecognizerSF, and official YuNet / SFace ONNX models. Existing UCRT64 installations are reused. Internet is used only by the manual installer. OpenCV pacman installs can require substantial disk space and may fail on outdated package databases; resolve normal MSYS2 package errors first. No paid API. A local copy of the two ONNX models can be used offline.
- Reuse_FFmpeg_Dependencies.cmd: original FFmpeg setup.
- Install_Face_Tracking.cmd: asks permission, installs OpenCV/pkgconf, downloads missing or invalid ONNX models, runs Build_Face_Engine.cmd.
- Build_Face_Engine.cmd: selects opencv5, opencv4 or opencv via UCRT64 pkg-config; compiles a candidate DLL, logs every stage to logs/face_engine_build.log, validates models and smoke-tests the Windows loader, then publishes the DLL and runtime directory. Offline when dependencies and models are present. It is separate from the base app's static build to keep original recording available even without OpenCV.
- Build_and_Run.cmd: builds and launches the main executable. If the DLL or models fail to load, the Face Tracking button displays an error instead of recording unconditionally.
- Model installer checks SHA-256 against the two model digests supplied in the v1.5.0 diagnostic; the offline build checks them again without downloading. Windows smoke test verifies DLL loading, six C ABI exports, YuNet/SFace initialization and one blank-frame YuNet inference. It does not verify SFace matching accuracy, real target tracking or live desktop capture. See face_models/README.txt for filenames and source.
- Keep the dist directory, runtime marker, and face_models directory with the app. If installed to a path OpenCV cannot open because of filename encoding, try a simple ASCII directory such as D:\GeoCapture.

## 2. Use it with a video you are authorized to record
1. Play a video, preferably pause on a clear frontal target face.
2. Set Duration (active recorded seconds), audio source (System for player sound, Microphone, Both, or None), encoder, and quality.
3. Click AI Face Tracking. Drag a rectangle around the entire video player content. Resize/move if needed. Choose Capture (or Capture + Copy).
4. The selector closes and a still snapshot of the rectangle appears. Green rectangles indicate detected faces. Click inside ONE desired face. No name is required. Esc cancels.
5. Resume the video; the capture app stays minimized. The worker repeatedly verifies that the selected face is visible in the rectangle, not merely that *any* face is present. The whole selected region is retained, including other people or background visible in the same accepted frame.
6. If the selected face vanishes or matching is ambiguous, recording pauses; detection continues. A matching face later resumes recording. No masks, black pause frames, or subtitles are added.
7. The main app displays active recorded seconds and the current status. Use Ctrl+Shift+R or restore the window and click Stop & Save to finish early (including while paused). If the global shortcut is unavailable, use the button. The configured duration caps **accepted video time**, not elapsed watching time; a separate search safety limit is max(300, 5 x requested seconds). If zero accepted frames exist, no output is published.
8. FFmpeg writes one compact H.264 MP4 with contiguous frame numbers. The audio is trimmed to the exact same accepted source slots, and the output is probed and decoded. If selected, the existing enhancement stage runs after validation; the original MP4 is verified before enhancement.
9. Diagnostics are available from the original Log button. No target images or embeddings are exported; the reference is session-local in RAM.

## 3. Design choices and limits
- Fixed rectangle, one selected face, **15 FPS** AI mode. This is a target rate, not a measured guarantee. Uses local CPU YuNet and SFace inference on frames downscaled up to 960 pixels along the long edge. Matching uses a conservative cosine threshold (0.55) and ambiguity margin (0.08). It is not a probability, nor calibrated Windows accuracy. A different pose, blur, small face, occlusion or scene change may miss the target; visually similar people may be confused. No persistent reference library, no external face lookup. No cloud upload.
- Each captured frame is checked before encoding. If inference/encoder misses a source slot, that slot and its audio are omitted (rather than duplicate a potentially absent frame). Slow CPU can therefore produce jump cuts; there is no guarantee of capturing all target appearances. No pre-roll or configurable loss/recovery threshold UI yet.
- No face-only crop, mask, or automatic pan. No simultaneous multiple targets. The rest of the rectangle is never blackened (except existing even-dimension padding). Annotation overlay is intentionally disabled during face recording; normal Rectangle annotation remains.
- GDI capture for this AI mode (AI needs CPU pixels), FFmpeg hardware encoder when available and probed; otherwise software encoder. AI inference is CPU-only in this implementation; DirectML and GPU inference are not included. Existing native GPU path remains for Rectangle.
- Audio is continuously sampled on the same source timebase into local temporary WAV files while waiting for a target. Only accepted slots enter the final audio; transient WAVs are deleted on normal completion/error/cancellation, but process crashes can leave temporary WAVs. WASAPI System/Microphone/Both are supported. DirectShow is explicitly rejected in Face Tracking because its exact clock is not available. Use None if no audio is required. Audio startup can contain brief silence.
- Face source timeline is quantized to 1/15 second. No deliberate DRM bypass. Protected content may be black or inaccessible.
- The first-run installer may need network and compatible model binaries; normal operation after setup is offline. No Windows runtime or AI accuracy claim until actual acceptance tests are complete.

## 4. Windows acceptance
1. Build base app, optional DLL, and verify both ONNX models load.
2. Test Rectangle create/move/resize/capture/copy; ensure mouse-up does not start capture.
3. Choose clear target A from video with faces A and B. A only -> B only -> A again. Confirm recording, paused, resumed and compact output; check B-only scene is absent and audio aligned.
4. Test no faces, wrong face, similar face, occlusion, close-up, profile, low light and rapid cuts. Confirm uncertainty never intentionally switches target, but document any false matches/misses.
5. Test stop while target present, stop while paused, no-target stop, wall timeout, 10 active second cap, System/Mic/Both/None, invalid model, missing DLL and GPU encoder fallback.
6. Verify output with FFprobe and playback. Compare decoded audio transitions to retained video scene cuts. Record observed FPS/dropped slots in diagnostic log.
7. Test high DPI/secondary monitor/negative coordinates, display change cancellation, and multiple consecutive sessions. Ensure no picker graphics in output and no stale target after stop.
8. Repeat default Rectangle, audio, quality enhancement, exports and annotation acceptance.

Use test.bat and optional python tests/face_ffmpeg_integration.py for synthetic timeline/audio validation. These regression tests do not validate the AI models, live Win32, or Windows hardware. The separate Build_Face_Engine.cmd smoke test validates only the DLL and basic model initialization/inference on your Windows machine.
