# Geo Instant Screen Capture Windows v1.5.0
**Intelligent Target Face Tracking, Automatic Recording Pause & Resume and Seamless Video Compilation Edition**

Developer: Geovanne Navalta · Windows 10/11 x64 · C++20 / Win32

## Quick start
1. Extract this source ZIP to a new directory and keep v1.4.0 as backup.
2. Run **Reuse_FFmpeg_Dependencies.cmd** to locate your existing FFmpeg and FFprobe.
3. For the new AI mode, run **Install_Face_Tracking.cmd**. It requests confirmation before using Internet to install UCRT64 OpenCV and download two models. It builds the optional local DLL. If the dependencies are already installed, run **Build_Face_Engine.cmd** instead and place the two model files in face_models.
4. Double-click **Build_and_Run.cmd** to build and launch the application. The normal recording build is independent of OpenCV; an unavailable face engine does not prevent normal Rectangle recording.
5. Run **test.bat** for portable and Windows-header regression tests.
6. See **FACE_TRACKING.md** for detailed workflow and limitations. Source ZIP only: no Windows executable, DLL, model, or FFmpeg binaries are bundled.

## Recording modes
- **Rectangle**: create, move and resize the selection; Capture/Enter is explicit. Select Only, Capture + Copy, Esc and existing keyboard gestures remain available.
- **AI Face Tracking**: replaces the old Freehand Brush button. Select a video rectangle; Capture opens a snapshot with detected faces. Click ONE target. The entire rectangle is captured only when that face matches. Missing or ambiguous target frames are excluded. The app keeps searching while paused. Ctrl+Shift+R stops and saves the accepted sequences.
- **Full screen, monitor, window or saved custom source**: the existing Start button uses the original capture pipeline. Window sources capture visible pixels, not hidden/covered windows.

## Existing capabilities
Original desktop and rectangle pipelines, FFmpeg hardware encoder selection and fallback, audio, quality enhancement (H.264/HEVC/AV1 depending on available encoders), settings, cursor and annotation controls, file and Base64 exports are retained. The AI mode separately uses GDI frames, local CPU inference, a bounded video queue, FFmpeg encoding and synchronized WASAPI audio compaction. No face mask, alpha/WebM, or auto crop in AI mode. Legacy brush implementation and tests are kept internally for regression/history but it is no longer exposed as a user mode.

For the existing features and architecture, see docs/README_v1.4.0.md (historical; ignore its old freehand UI instructions). Current test status is in TEST_REPORT.md.
