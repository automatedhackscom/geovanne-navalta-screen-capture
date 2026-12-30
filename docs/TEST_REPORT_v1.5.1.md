# v1.5.1 validation report — 2026-12-29
Baseline: Geo_Instant_Screen_Capture_Windows_v1.5.0.zip
SHA-256: ee255ff28258115da2dd84a01ff5afd4e21c5fec4074406027f4e99f4eea0c5b
Original archive untouched; edited into separate project directory.

## Confirmed diagnosis
User's Windows diagnostic: UCRT64 g++ 16.2.0, OpenCV 5.1.0,
opencv5.pc present and opencv4.pc absent. Original build script hardcoded
opencv4, causing exit before compilation. The new script resolves opencv5,
opencv4 or opencv at build time. MSYS2 package listing confirms OpenCV 5
includes the object detection face header and opencv5.pc.
Reference: https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-opencv?repo=ucrt64

## Executed locally
- Bash syntax check: PASS.
- Seven portable mocked orchestration tests: PASS. Includes OpenCV 5 priority,
  4 fallback, generic fallback, missing package, linker failure, invalid model
  and loader/smoke failure. The mock uses the actual Bash workflow with a
  disposable fake UCRT64 prefix and project path containing spaces. Verified
  failed attempts retain the prior DLL and runtime marker, successful attempts
  publish only after validation, temporary build directories are removed,
  quoted compiler flags are parsed and errors go into the log.
- 12 portable C++20 regression suites: PASS (core, preferences, annotation,
  audio, region selector, freehand, stream, brush, interior fill, quality,
  capture compatibility, face timeline).
- Win32 adapter selector source guard: PASS.
- Synthetic FFmpeg integration: PASS (75 source slots -> 45 retained frames,
  3 seconds H.264 + AAC, absent audio excluded, output decodes).
- Compared source to original: only face engine pointer validity expression
  and app version strings/resources changed under src; all recording and
  selection logic, face matching and worker code are unchanged.

## NOT executed here
This workspace is Linux and has no MSYS2/Windows runtime, OpenCV development
library or ONNX model files. Windows CMD and PowerShell execution, actual
OpenCV 5.1.0 link compatibility, real DLL dependencies, actual model inference,
Win32 main app build, live face matching and desktop/GPU/WASAPI recording have
not been tested here. A source ZIP is provided, not prebuilt Windows binaries.
The new Windows smoke test will check the actual DLL and both model
initializations plus a blank-frame YuNet inference on the target machine.
It does not measure face recognition accuracy or validate real SFace matching.

## Windows acceptance
Copy the two verified ONNX models to face_models, then double-click
Build_Face_Engine.cmd. A successful run must print OpenCV package opencv5
(5.1.0 on Geo's computer), DLL compile/link, model SHA256, Windows DLL load,
all six ABI exports, both ONNX initializations, blank-frame inference and
publication success. If unsuccessful, send logs/face_engine_build.log.
Then run Build_and_Run.cmd, test.bat, and the live acceptance cases in
FACE_TRACKING.md. No reinstall is required if dependencies/models validate.
