# Geo Instant Screen Capture Windows v1.5.1
**OpenCV 5 Compatibility, Adaptive Dependency Detection & Face Engine Build Recovery Edition**

Developer: Geovanne Navalta · Windows 10/11 x64 · C++20 / Win32

## Quick start — upgrade from v1.5.0
1. Close Geo Instant Screen Capture. Extract this source ZIP to a new folder and keep v1.5.0 as backup.
2. Copy the two existing ONNX files from the old `face_models` folder into the new `face_models`. Do not copy an old Face Engine DLL or version marker. Run **Reuse_FFmpeg_Dependencies.cmd** to locate existing FFmpeg and FFprobe.
3. Because OpenCV and pkgconf are already installed on Geo's UCRT64 system, double-click **Build_Face_Engine.cmd** first. Offline build: auto-selects `opencv5`, then `opencv4`, then `opencv`. It verifies SHA-256, compiles and links the API, loads the DLL and checks all exports, initializes both ONNX models and executes one blank-frame YuNet inference. Only then does it publish the DLL.
4. If dependencies/models are actually missing or invalid, use **Install_Face_Tracking.cmd** (asks before internet/package installation). Existing verified files are reused; mismatching downloads are rejected. For a nonstandard MSYS2 path, set the `MSYS_ROOT` Windows environment variable.
5. When the face build says PASS, double-click **Build_and_Run.cmd**. The normal recording build remains independent of OpenCV.
6. On any build failure, send **logs/face_engine_build.log** rather than reinstalling blindly. The log contains the selected pkg-config identifier, actual version, flags, compiler output and failed validation stage. It is overwritten per attempt.
7. Run **test.bat** for Windows regression tests. See **FACE_TRACKING.md** for detailed workflow, limits and Windows acceptance. Source ZIP only; no Windows executable, DLL, ONNX model, or FFmpeg binary is bundled.

## Recording modes
- **Rectangle**: create, move and resize the selection; Capture/Enter is explicit. Select Only, Capture + Copy, Esc and existing keyboard gestures remain available.
- **AI Face Tracking**: replaces the old Freehand Brush button. Select a video rectangle; Capture opens a snapshot with detected faces. Click ONE target. The entire rectangle is captured only when that face matches. Missing or ambiguous target frames are excluded. The app keeps searching while paused. Ctrl+Shift+R stops and saves the accepted sequences.
- **Full screen, monitor, window or saved custom source**: the existing Start button uses the original capture pipeline. Window sources capture visible pixels, not hidden/covered windows.

## Existing capabilities
Original desktop and rectangle pipelines, FFmpeg hardware encoder selection and fallback, audio, quality enhancement (H.264/HEVC/AV1 depending on available encoders), settings, cursor and annotation controls, file and Base64 exports are retained. The AI mode separately uses GDI frames, local CPU inference, a bounded video queue, FFmpeg encoding and synchronized WASAPI audio compaction. No face mask, alpha/WebM, or auto crop in AI mode. Legacy brush implementation and tests are kept internally for regression/history but it is no longer exposed as a user mode.

For the existing features and architecture, see docs/README_v1.4.0.md (historical; ignore its old freehand UI instructions). Current test status is in TEST_REPORT.md.
