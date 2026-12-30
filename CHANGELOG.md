# v1.5.4 — Verified Settings Persistence, Asynchronous AI Tracking, Adaptive GPU/CPU Performance & Frame Timing Recovery
- All 15 improvements documented in README.md and FACE_TRACKING.md. Retained previous features and ABI exports; rebuild the optional DLL for the new versioned exports.
- Split GDI producer from AI/encoder processing. Source timestamps, bounded freshness and queue diagnostics avoid associating stale matches with new frames.
- Verified settings readback, derived preset restoration and explicit confirmation. CPU default, optional OpenCL warmup/benchmark and permanent slow-backend fallback. Adaptive resolution hysteresis, safer scene checks, adjustable identity rival margin and duration caps.
- Portable tests and FFmpeg integration are distinct from native Windows validation; see TEST_REPORT.md.

# v1.5.3 — Advanced AI Tracking and Adaptive Recording

Extends v1.5.2 with configurable tracking presets and thresholds, appearance-based object/multi-target tracking, reacquisition and learned face angles, bounded pre-roll, independent duration policy, smart crop, scene detection, profile slots, diagnostics, adaptive resolution/OpenCL path and two additional continuous-audio combinations. The original desktop/rectangle, export, enhancement and basic audio pipelines remain unchanged. See README.md, FACE_TRACKING.md and TEST_REPORT.md for limitations and validation.

# v1.5.2 — Independent Audio Continuity, Intelligent Face Tracking & Advanced Audio-Video Synchronization Edition
- Add Face options dialog and persistent OFF-by-default continuous audio preference.
- Add full-clock black/last verified freeze and separate full-session AAC M4A modes, using the selected WASAPI System, Microphone or Both source(s).
- Keep independent source-clock audio duration and verified target video frame counters; early Stop & Save timestamp; total session duration cap for continuity.
- Fill missed/missing video slots with safe fallback frames, never with unverified screen pixels. Exact compact audio behavior remains default; separate output retains compact target MP4 audio and full M4A.
- Validate exact encoded video frame count, synchronized durations, M4A metadata and complete decode; retain verified separate audio if no valid compact MP4 is produced at finalization. Add Play audio action and audio-only clipboard/file behavior.
- Retain adaptive OpenCV 5/4 setup, target matching, normal rectangle, GPU encoder, annotations and legacy settings code. Tests use synthetic audio/video; Windows device/GUI inference validation remains pending.

# v1.5.1 — OpenCV 5 Compatibility, Adaptive Dependency Detection & Face Engine Build Recovery Edition
- Fix the confirmed v1.5.0 dependency check failure on MSYS2 OpenCV 5.1.0: prefer opencv5, then fall back to opencv4 or opencv using UCRT64 pkg-config.
- Separate shell build script with actual version, flags, stage-specific errors and persistent compiler/linker log; detect UCRT64 root and reuse installed dependencies.
- Support project paths with spaces, validate pinned model hashes offline, and reuse verified files rather than reinstalling or downloading again.
- Verify candidate DLL loading and C ABI exports, initialize both ONNX models, and run blank-frame YuNet inference before publishing. Preserve existing DLL on ordinary compile/model/smoke failure.
- Use portable smart-pointer validity check for OpenCV API compatibility. No changes to detection/matching thresholds, face-gated timeline, recording engines, GPU encoding, selectors, audio or UI layout. Version labels updated.
- Linux portable regression and simulated build-flow tests are separate from the Windows UCRT64 runtime acceptance test.

# v1.5.0 — Intelligent Target Face Tracking, Automatic Recording Pause & Resume and Seamless Video Compilation Edition
- Replace visible Freehand Brush mode with AI Face Tracking, adjustable video rectangle and face target picker.
- Add optional native OpenCV YuNet/SFace DLL, selected-face matching, ambiguity rejection, continuous search and local session-only reference.
- Add distinct face worker, compact accepted-frame timeline, auto pause/resume, active duration limit and Stop & Save; no masking, crop or black pause frames.
- Align audio from WASAPI using the same accepted time slots; validate compact H.264/AAC MP4, then use existing optional quality enhancement.
- Retain original Rectangle, desktop, encoder, export, audio and settings behavior; internal legacy brush code remains for regression. Face mode has separate 15 FPS CPU inference path; optional FFmpeg GPU encoding.
- New opt-in dependency setup and face timeline/integration tests. Actual Windows build, DLL/model loading and live tracking remain unverified.

# v1.4.0 — Smart Interior Mask Filling & Original Adjustable Rectangle Restoration Edition
- Automatic interior filling of completed closed Smart Brush strokes (one or multiple disconnected shapes). Exact binary mask preview/export; open strokes remain unfilled. Exterior remains black by default; MP4 and QSV unchanged.
- Iterative scanline exterior flood fill, cropped scratch buffer, compact explicit eraser flags, and single-transaction outline + fill undo. Preserve intentional holes and reset stale exclusion flags on empty selection.
- Removed legacy instant rectangle flag and Win32 mouse-release auto-confirm. Create, move and resize are always nonterminal. Capture/Enter explicitly starts recording; Select Only, Capture + Copy, Cancel and normal keyboard adjustments retained.
- Updated version/build/help text. Added two-circle normal and enhanced MP4 integration, independent BFS mask oracle and explicit-confirmation regression plus source-level Win32 wiring guard.
- No unrelated source or GPU encoding changes; Linux tests passed, Windows actual GUI/hardware acceptance remains necessary.

# v1.3.9 — Smart Brush Freehand Selection, Adaptive Frame Scheduling & GPU Recording Optimization Edition
- Direct paint selection replaces lasso; no enclosing outline or closure. Multiple disjoint strokes, adjustable circular brush, temporary right-button erase, permanent Erase, undo, clear, live outline, accessible floating toolbar, explicit Record/Enter.
- Exact physical-pixel capsule scan conversion, tight mask bounds, bounded tile history, same existing GPU/GDI masking and transparent WebM logic.
- Original Rectangle/source controls and all previous export, audio, annotation, quality and settings logic retained.
- Best-effort exact-size synthetic preflight during brush editing, reuse only matching successful command; actual-size verification and fallback retained.
- Adaptive QPC timer, avoid capture/readback on full queue, one recyclable buffer, distinguish idle/pressure/scheduler/deadline slots, non-modal recording notices.
- New portable brush and scheduler tests and actual brush mask-to-MP4/WebM integration. Windows hardware performance remains to be measured.

# v1.3.8
- Restored Rectangle, Shift adjustment, source dropdown, Refresh and selected-source Start.
- Freehand solid stroke, dashed closing guide, start marker and exact collinear point coalescing.
- Session cache for successful native streaming encoder probes; failures remain retryable.
- Existing GPU paths, quality enhancement and bounded streaming preserved. No new zero-copy claim.

# Changelog — Geo Instant Screen Capture


## v1.3.7 — Intel Iris Xe GPU-Resident Recording, Instant Freehand Selection & Direct MP4 Encoding
- New single Freehand flow; Start and shortcut open the same physical-coordinate selector. Removed rectangle/source-choice controls from current UI, retain original source implementation and preferences for historical compatibility.
- Removed the live raw BGRA disk spool. Bounded timestamped frame queue, pipe-based FFmpeg encoding, exact frame count verification and startup hardware/CPU fallback. Preserve immediate first frame; repeated slots logged.
- Intel DXGI Desktop Duplication, D3D11 crop/mask shader, pointer shape composition and GPU readback path; independently gated D3D11 NV12 / hardware MF surface writer in Original bitrate mode. Native Windows compatibility is not yet proven.
- Keep audio mux, Base64, annotation, quality enhancements and transparent WebM; WebM alpha now derived from one static mask plus compressed MP4 instead of full raw frames.
- Optional per-process GPU Engine counters, FFmpeg and application CPU/RAM samples and detailed route logs.
- Existing FFmpeg reference/copy utility with executable checks and SHA-256 copy verification; no new external dependencies or driver install. Updated build and resource metadata, ten regression suites and synthetic live pipe integration.

## v1.3.6 — Pixel-Accurate Region Selection, Instant Recording & Freehand Capture
- Native physical-pixel BitBlt acquisition for selected custom rectangles and freehand bounding boxes; Per-Monitor V2 manifest and ClientToScreen conversion.
- Initial frame acquired immediately after selector dismissal, before FFmpeg startup; no live capture trials in the region path.
- Freehand even-odd shape preview, automatic closure and interior-only antialiasing; mask exterior before temporary frame storage; odd canvas padding never adds desktop pixels.
- Optional custom solid color and VP9-alpha WebM companion; MP4 output and clipboard features remain available.
- Retain existing adjustable rectangular toolbar through Shift, and retain old desktop/monitor/window capture path.
- Native QPC scheduling, measured first-frame delay, repeated-slot diagnostics, checked temporary disk buffer, deferred GPU/CPU encoding of identical captured frames.
- Optional new preferences, backward-compatible schema, native audio alignment and independent DirectShow capture, source-quality enhancement reuse.
- Added freehand unit suite and real synthetic FFmpeg H.264/VP9 integration. Windows live testing remains required.

## v1.3.5 — FFmpeg Capture Command Recovery & Custom Resolution

- Removed input-scoped thread_queue_size from desktop and DirectShow; separated input and output command construction.
- Added FFmpeg version, device and encoder enumeration, full command/exit logging, shared input preflight with bounded optional probe-hint retry, actual per-encoder MP4 preflight and input-error classification.
- Added custom output dimensions (even 32–4096) and Fit, Fill, Stretch and Pad modes, persisted with backward-compatible defaults.
- Added command/scaling tests and synthetic FFmpeg capture-output and custom-size integration tests.
- Existing selector, annotations, WASAPI, clipboard, original retention and offline workflow unchanged. No AI.


## v1.3.4 — Win32 Compiler Compatibility & Build Stabilization Edition

- Renamed the duration validation lambda from `near` to `isDurationClose` and all three call sites; no change to validation thresholds.
- Renamed the small font member to `smallFont` to avoid potential legacy RPC macro collision.
- Separated the two independent WASAPI file checks into explicit blocks, resolving misleading indentation without changing check order or behavior.
- Added a Windows-header/legacy-macro regression target to test.bat and updated release/version metadata.
- No change to capture, video enhancement, audio, clipboard, settings, or offline dependencies.


## v1.3.3 — Advanced Video Quality Enhancement & Intelligent Encoding Edition

- Added native-resolution, quality-target acquisition with bounded video queue; retains Original / Instant mode.
- Added quality settings dialog and backward-compatible optional settings for quality preset, output codec, target size, sharpening (including upscale-adaptive), light denoise, color, 4:4:4 CPU mode and original retention.
- Added H.264 / HEVC / AV1 post-processing with real encoder probes, CPU fallback, AAC stream copy, Lanczos scaling and background FFmpeg progress.
- Validates enhanced dimensions, duration, codec, frames, FPS, pixel format and audio, then fully decodes before publishing. Preserves verified original on failure or cancel.
- Hybrid clipboard falls back to actual MP4 file for oversized Base64; text modes retain the existing safety limit.
- Updated Windows resource version and launch/build scripts. No new runtime dependency or AI model. No stale compiled binary.
- Existing selector event coordinator, annotation, audio, preference storage and core regression tests retained.


## v1.3.2 — Selector Button Event Recovery & Win32 Mouse Capture Synchronization Edition

### Primary defect & root cause
In v1.3.1, `WM_LBUTTONUP` in `src/region_selector_win.hpp` called `ReleaseCapture()` **before** `model_.onPointerUp(pt)`. Because Win32 `ReleaseCapture()` can synchronously deliver `WM_CAPTURECHANGED` to the same window procedure, `model_.onMouseCaptureLost()` cleared `pressedAction_` and transitioned `ButtonPressed -> Selected` before `onPointerUp(pt)` executed, leaving no pressed button to dispatch. This directly explains all four unresponsive toolbar buttons (`Capture`, `Capture + Copy`, `Select Only`, `Cancel`).

### Event ordering change
- **Before (v1.3.1)**: `WM_LBUTTONUP` -> `ReleaseCapture()` -> synchronous `WM_CAPTURECHANGED` -> `onMouseCaptureLost()` (clears `pressedAction_`) -> `onPointerUp(pt)` (no-op).
- **After (v1.3.2)**: `WM_LBUTTONUP` -> `PointerEventCoordinator::onPointerUp(pt)` -> `model_.onPointerUp(pt)` commits state/action first -> snapshot `TerminalResult` -> if terminal, `dispatchTerminalOnce()` (guarded intentional capture release + single `finishWith`); if nonterminal, `releaseOwnedCaptureSafely()` (scoped guard ignores synchronous `WM_CAPTURECHANGED`).

### Changes
- `src/region_selector.hpp`: Added production `PointerEventCoordinator` (shared by Win32 overlay and regression tests), `HitZone::ToolbarGap` (neutral dead zone between buttons), and final pointer position application in `SelectorModel::onPointerUp` for `Moving`/`Resizing` even without a trailing `WM_MOUSEMOVE`.
- `src/region_selector_win.hpp`: Wired `WM_LBUTTONDOWN`, `WM_MOUSEMOVE`, `WM_LBUTTONUP`, `WM_CANCELMODE`, `WM_CAPTURECHANGED`, `Esc`, and `Enter` through `PointerEventCoordinator`. Verifies `GetCapture() == w` after `SetCapture()`, logs `GetLastError()` on `UpdateLayeredWindow` failure, adds thread ID / session ID / gesture ID / event sequence to diagnostics, and bumps class name to `GeoRegionSelectorV132`.
- `src/main.cpp`: Added `activeRegionSession`/`pendingRegionSession` to reject stale `WM_REGION` messages, checked `PostMessageW(WM_REGION)` return value with visible/logged recovery on failure, verified `refreshSources(true)` explicitly selects the `custom` source (never falling back to full desktop), and cleared `g.forceCopyOnce` on all error/cancel paths.
- `tests/region_selector_test.cpp`: Reproduced the old v1.3.1 bug sequence, tested the real `PointerEventCoordinator` with synchronous `onCaptureChanged(false)` reentrancy across all four buttons independently, plus toolbar gap, release-on-different-button, external loss, capture-acquisition failure, duplicate-up, terminal reentrancy, `CancelMode`, and final pointer position on move/resize.
- `src/app.rc`, `assets/app.manifest`, `build.bat`, `README.md`, `CHANGELOG.md`, `TEST_REPORT.md`: Updated to `v1.3.2`.

## v1.3.1 — Interactive Selector Recovery, Event Handling & Hardware Encoder Stability Edition

### Root causes identified & fixed
1. **Selected rectangle was click-through (`alpha = 0`)**: In v1.3.0, `src/region_selector_win.hpp` cleared the selected interior to `0x00000000` (alpha=0). Win32 `UpdateLayeredWindow` treats `alpha == 0` pixels as hit-test transparent (`HTTRANSPARENT`), passing clicks inside the selection through to the desktop/app underneath so dragging failed. Fixed by filling the clear interior with `0x01000000` (`alpha = 1`, 0.39% opacity — visually clear, hit-test opaque).
2. **Missing explicit Win32 mouse/activation/lifecycle handlers**: Added explicit `WM_NCHITTEST` (`HTCLIENT`), `WM_MOUSEACTIVATE` (`MA_ACTIVATE`), `WM_ERASEBKGND`, `WM_PAINT`, `WM_LBUTTONDBLCLK`, `WM_CANCELMODE`, and `WM_NCDESTROY` handling, disabled `CS_DBLCLKS`, and added `SetWindowPos(HWND_TOPMOST, ...)`.
3. **Missing `ButtonPressed` state & toolbar alpha hardening**: Added `State::ButtonPressed` to `SelectorModel` (`src/region_selector.hpp`) so pressing a toolbar button never moves/resizes the selection, releasing outside cancels cleanly, releasing on the same button dispatches exactly once, and `WM_CAPTURECHANGED` / `WM_CANCELMODE` always recover cleanly. Floating toolbar chrome and buttons now render at full `alpha = 255`.
4. **Intel QSV `yuv420p` incompatibility**: `src/core.hpp` previously hardcoded `yuv420p` and sent `libx264`-only flags generically. Added `pixelFormatForEncoder()` (`nv12` for `h264_qsv`, `yuv420p` for others), `encoderSpecificArgs()`, and `encoderProbeArgs()` so QSV uses `-vf scale=WxH,format=nv12` and `-pix_fmt nv12`.
5. **Repeated NVENC `nvcuda.dll` probe failures**: Added `hasNvencRuntime()` (`LoadLibraryExW(L"nvcuda.dll", ..., LOAD_LIBRARY_SEARCH_SYSTEM32)`) and session-scoped probe caching in `src/main.cpp` keyed by `{ffmpegPath, encoder, width, height, fps}`. In Auto mode, `h264_qsv` is prioritized ahead of `h264_nvenc`, and unavailable NVENC is skipped cleanly without repeated probing.
6. **FFmpeg `gdigrab` probesize warning**: Added `-probesize 10M -analyzeduration 1000000` before `-f gdigrab` with explicit `-framerate` before `-i desktop`.
7. **FFprobe & missing AAC diagnostics**: Added portable `parseFfprobeCompact()` and `probeMeetsExpectations()` in `src/core.hpp`. `verifyClip()` now logs `stream_count`, `video_codec`, `width x height`, `fps`, `nb_frames`, `audio_codec`, durations, and `file_bytes`, and rejects empty WAV buffers (`<= 44` bytes). Video-only output is accepted only when audio is intentionally disabled.
8. **Optional Selector Debug Mode**: Added `selector_debug_mode` and `selector_debug_visual` (both `false` by default, backward compatible in `settings.ini`) with timestamped event logging and optional yellow/magenta hit-box outlines.

### Modified files
- `src/core.hpp`, `src/region_selector.hpp`, `src/region_selector_win.hpp`, `src/preferences.hpp`, `src/main.cpp`
- `src/app.rc`, `assets/app.manifest`, `build.bat`
- `tests/core_test.cpp`, `tests/region_selector_test.cpp`, `tests/preferences_test.cpp`
- `README.md`, `CHANGELOG.md`, `TEST_REPORT.md`

## v1.3.0 — Advanced Interactive Region Selector & Precision Capture Edition

### Summary
Replaces the immediate-finalize drag selector in v1.2.0 with a persistent, interactive, per-pixel alpha region selector modeled after the specification provided in the master development instructions (note: no reference MP4 video was attached in the preparation environment; visual styling and interactive behaviors follow the written specification verbatim).

### New features
- **Dedicated selector core (`src/region_selector.hpp`)**: Platform-independent C++20 state machine (`Idle`, `Creating`, `Selected`, `Moving`, `Resizing`, `Confirming`, `Cancelled`) with normalized rectangle math, negative multi-monitor coordinate support, minimum size enforcement (`32 × 32` physical pixels), edge-crossing clamping that keeps opposite edges anchored, larger invisible handle hit-testing, and DPI-scaled layout helpers.
- **Native Win32 per-pixel alpha overlay (`src/region_selector_win.hpp`)**:
  - Uses `UpdateLayeredWindow` with a 32-bit top-down premultiplied BGRA DIB section so the surrounding desktop is dimmed with translucent black while the selected region remains completely clear and undimmed.
  - Thin cyan selection border (`#00CFE8`, 1–4 DPI-scaled px) and 8 cyan resize handles (`#38D9F5`, corners and edges) with Windows resize cursors (`IDC_SIZENWSE`, `IDC_SIZENESW`, `IDC_SIZENS`, `IDC_SIZEWE`) and `IDC_SIZEALL` inside the selection.
  - Dragging anywhere inside the selection moves it across the virtual desktop while keeping width/height intact and clamping to desktop boundaries.
  - Live physical pixel dimension pill (e.g. `1280 × 720 px`, optional coordinates) that automatically repositions when space above the selection is limited.
  - Floating action toolbar near the bottom-right corner (flips above when near the bottom edge) with hover/pressed states: **Capture** (blue), **Capture + Copy** (green), **Select Only** (slate), and **Cancel** (dark gray).
  - Keyboard controls (`WM_KEYDOWN` and `WM_SYSKEYDOWN`): `Esc` cancel, `Enter` select only, `Ctrl+Enter` capture, `Ctrl+Shift+Enter` capture + copy, `Arrow` / `Shift+Arrow` move by 1 / 10 px, `Alt+Arrow` / `Alt+Shift+Arrow` resize by 1 / 10 px.
  - Capture-loss recovery (`WM_CAPTURECHANGED`), display-change cancellation (`WM_DISPLAYCHANGE`), single-instance guard, and `DwmFlush()` compositor settle before starting FFmpeg recording.
- **Persistent selector preferences (`src/preferences.hpp`)**: Added backward-compatible `schema=1` keys (`selector_border_color`, `selector_border_width`, `selector_handle_size`, `selector_overlay_opacity`, `selector_show_dimensions`, `selector_show_coordinates`, `selector_restore_last`, `selector_show_toolbar`) in `%LOCALAPPDATA%\GeoInstantScreenCapture\settings.ini`. Missing keys in v1.2.0 settings files fall back to defaults without resetting any existing preferences.
- **Automated unit tests (`tests/region_selector_test.cpp`)**: Portable C++20 regression suite covering options/hex colors, 4-direction normalization, all 8 resize handles, edge crossing, minimum size, move/clamp, hit-testing, toolbar/label repositioning, negative multi-monitor coordinates, keyboard adjustments, capture-loss recovery, last-selection restore, display-change clipping, and state transitions.

### Modified files
- `src/main.cpp`: Replaced `regionProc()` / `selectRegion()` with `WindowsRegionSelector`, added `forceCopyOnce` support for **Capture + Copy** without altering the saved `autoCopy` preference, added odd-dimension notice in status bar, updated version subtitle to `v1.3.0`, and cleaned up selector on `WM_DESTROY`.
- `src/preferences.hpp`: Added `region::Options selector` and backward-compatible serialization/validation.
- `src/app.rc`: Updated `FILEVERSION`/`PRODUCTVERSION` and version strings to `1.3.0`.
- `assets/app.manifest`: Updated assembly version to `1.3.0.0`.
- `build.bat`: Updated build banner to `v1.3.0`.
- `test.bat`: Added compilation and execution of `tests/region_selector_test.cpp`.
- `tests/preferences_test.cpp`: Added assertions for selector options, invalid value recovery, and v1.2.0 backward compatibility.
- `README.md`, `TEST_REPORT.md`: Updated documentation and verification status.

### Preserved unchanged
- `src/core.hpp`, `src/wasapi.hpp`, `src/wave.hpp`, `src/annotation_core.hpp`, `src/annotation_win.hpp`, `src/preferences_store.hpp`, `src/resource.h`
- `assets/geo_capture.ico`, `assets/geo_capture.png`
- `run.bat`, `install_ffmpeg.bat`, `examples/*`, `tools/README.txt`
- `tests/core_test.cpp`, `tests/audio_test.cpp`, `tests/annotation_test.cpp`

### Known limitations
- No reference MP4 video was attached in the preparation environment; styling and interactions were implemented from the written specification.
- Native Win32 compilation (`D:\msys64\ucrt64\bin\g++.exe`) and Windows runtime tests (multi-monitor mixed DPI, live `UpdateLayeredWindow` rendering, `gdigrab` exclusion, WASAPI audio, annotations) could not be executed in the Linux preparation environment and must be verified on Windows 10/11 x64.
- Very large virtual desktops (> 32,767 px per side or > 64 million pixels) gracefully reject opening the full-desktop DIB overlay.
