# v1.4.0 validation — 2026-12-29
Baseline: Geo_Instant_Screen_Capture_Windows_v1.3.9.zip
SHA-256: 65a94885715a6f64aba542f6bf6ae3001c8ff10485814a17947f3c3f20f94eeb
Extracted to a separate working directory; prior ZIP unchanged.

## Fixed root causes
- The brush previously exported stroke coverage only; circle centers were
  not selected. Completed painted enclosures now fill their interiors.
  One exact immutable bitmap is both the preview and native mask.
- The Win32 rectangle mouse-up handler used instant_ to bypass the otherwise
  adjustable state machine. This flag and automatic confirmation branch
  have been removed. Enter previously meant Select Only without modifiers;
  now it explicitly records, and Select Only remains a toolbar action.

## Actual executed validations (Linux)
- 12/12 portable C++20 regression suites: PASS.
- New interior fill: two independent filled circles; all tested interior
  pixels selected; gap and exterior excluded; concave enclosure; multi-stroke
  closure; open curves; clipped open boundary; erase, undo, clear, repaint;
  empty-canvas exclusion reset; 100 independent full-screen BFS oracle
  comparisons of randomly generated open/closed strokes: PASS.
- Rectangle coordinator: initial drag/release, reposition, resize, keyboard
  adjust all nonterminal; Enter/Ctrl+Shift+Enter emits exactly one final
  action with final rectangle; existing toolbar buttons and cancel still
  tested: PASS.
- tests/selector_wiring_test.py: source-level guard on actual Win32 handler
  prevents accidental return of instant_ / mouse-release confirmation,
  verifies explicit keyboard confirmation and main app outcome routing: PASS.
- C++ fixture for actual Smart Brush two-circle mask -> production H.264 pipe
  argument chain -> production quality-enhancement argument chain: PASS.
  Decoded both MP4s (298x118, 30 frames, 2 seconds each). Verified bright
  distinct original interior colors, including both centers; black between
  circles and outside; no raw BGRA spool on disk. This is synthetic footage,
  not a live Windows screen capture. Compression may soften the edge pixels.
- Re-ran prior open-stroke/eraser H.264 + VP9 alpha integration, native-region
  H.264/VP9, 800x600 / 30 FPS / 10 seconds (300 frames), H.264/HEVC/AV1
  quality, audio preservation, all custom scale modes: PASS.
- AddressSanitizer + UndefinedBehaviorSanitizer interior-fill test: PASS
  (leak detection disabled because tracing prevents LeakSanitizer).
- Previous GPU/native worker/FFmpeg pipeline unchanged. Windows UCRT64
  compilation, real Win32 overlay and Intel Iris Xe hardware recording are
  NOT RUN in this Linux environment. No prebuilt EXE and no new zero-copy
  claim.

## Mandatory Windows acceptance for the reported defects
1. Extract separately, run Reuse_FFmpeg_Dependencies.cmd then
   Build_and_Run.cmd. Confirm version 1.4.0 and run test.bat.
2. Select Freehand Brush, draw two separated closed circles on bright
   content; on each release their whole interior must become clear in the
   overlay, and the gap remains dim. No recording before Record/Enter.
   Record using MP4 with default black background. Play both source and
   enhanced MP4. Confirm entire interiors show original screen pixels,
   the gap and outside stay black, and no overlay is recorded.
3. Repeat with one open stroke, concave loop, right-drag erase, Undo,
   Clear and repaint. Explicitly erased pixels must stay excluded.
4. Click Rectangle (without modifiers). Drag and release; app must stay
   in selector. Move by dragging interior; resize using each handle.
   Press Enter or click Capture only after adjusting. Confirm recording
   uses final bounds. Also test Select Only, Capture + Copy, Esc and
   Shift-opening previous selection; mouse release must never start.
5. Confirm the original dropdown, audio, quality, annotation, optional
   WebM, and existing QSV / fallback behavior. Review actual diagnostics,
   including raw_frame_disk_buffer_bytes=0.
6. If Python is installed, run python tests/selector_wiring_test.py and
   python tests/stream_ffmpeg_integration.py with FFmpeg on PATH.

---

# v1.3.9 validation — 2026-12-29
Baseline: Geo_Instant_Screen_Capture_Windows_v1.3.8.zip
SHA-256: 2491875f636ac64208e04a3abad22661494eb060cc40543ada5c5100e70d0ea0
Extracted into a fresh working directory; previous ZIP unchanged.

## User's v1.3.8 runtime evidence (not v1.3.9 results)
1780×1020, 15 seconds at 30 FPS: 450 encoded, 376 live, 74 repeated
(16.44%), 42 rejected queue pushes, queue capacity 12 / 87,148,800 bytes.
First frame 78 ms, selected-size synthetic probe 1000 ms, D3D11 GPU mask
with CPU readback -> h264_qsv; raw disk frame buffer 0 bytes. AAC track
mean/max -91 dB (silence in this recording; cause unknown).
This motivated adaptive backpressure, earlier best-effort probing and
separate idle/performance counters. No controlled speedup is claimed.

## Executed in Linux environment
- 11/11 portable C++20 regression suites: PASS (core, audio, preferences,
  annotation, rectangle/selector state, quality, compatibility, legacy
  freehand, queue, Win32 macro simulation, new brush/scheduler).
- Brush test: 120 randomized capsules vs independent pixel-center
  point-to-segment distance oracle; open strokes, disconnected regions,
  eraser, undo, clear, negative virtual origin, clipped edges, tight bounds,
  minimum size, exterior mask, frame-accounting categories: PASS.
- Direct FFmpeg pipe H.264/VP9 alpha test: exact 30 frames/2 seconds: PASS.
- Re-ran existing native-region H.264/VP9 alpha integration and quality
  integrations (H.264, HEVC, AV1, 4:2:0/4:4:4, audio retention, all custom
  scaling modes): PASS.
- AddressSanitizer + UndefinedBehaviorSanitizer brush test: PASS with
  leak detection disabled (sandbox tracing prevents LeakSanitizer).
- 800×600, 30 FPS, 10-second synthetic stream, 300 frames exactly,
  28,226-byte MP4 for a static solid-color synthetic input: PASS.
- Actual C++ brush fixture -> H.264 + VP9 alpha: disconnected strokes,
  erased hole, exterior sentinel replaced and transparent padding: PASS.
- No raw video disk spool in the integration. Existing source/test fixtures
  and dependency-reuse utility retained.
- Windows UCRT64 compile, live GUI, Intel Iris Xe QSV/MF, high-resolution
  Windows timer, actual first-frame latency and performance delta: NOT RUN
  on this Linux machine. No prebuilt Windows EXE or zero-copy guarantee.

## Windows acceptance (v1.3.9)
1. Extract separately. Run Reuse_FFmpeg_Dependencies.cmd then
   Build_and_Run.cmd. Header and executable version must be 1.3.9.
   Optionally run test.bat (11 suites).
2. Choose Freehand Brush. Paint an open straight line, lift and paint
   a disconnected region. Neither release should start recording.
   Resize with wheel; erase a hole with right mouse; undo and clear.
   Tab hides toolbar, including for painting under it. Enter/Record
   confirms; Esc cancels. Test negative monitor origin and mixed DPI.
3. Put moving color bars/counter under the painted parts and different
   color outside. Record 15s/30 FPS at Native; use same settings and
   approximately 1780×1020 for comparison. Check MP4 exterior + WebM alpha.
   Confirm overlay never appears in first frame, previous Rectangle kept.
4. Test Rectangle drag/release and Shift-adjustable workflow, source
   dropdown and Start, system audio playing known sound, no-audio mode.
5. Inspect log: Selection mode Smart Brush, selected pixel count,
   first frame delay, speculative probe (if valid and matching), actual
   encoder route, scheduler timer, queue high water and four repeat
   categories. fresh + idle + backpressure + scheduler + deadline must
   equal encoded total. Backpressure is skipped capture, not measured
   unique desktop content. Verify raw_frame_disk_buffer_bytes=0.
6. Test repeat capture with Auto/Intel, Original bitrate vs High quality,
   cursor on/off, cancellation and optional safe streaming build.
   Send log and screenshot for actual latency/GPU compatibility review.

---

# v1.3.8 validation
- Ten portable C++ regression executables compiled and passed on Linux, including new exact collinear path coalescing and reversal checks.
- FFmpeg synthetic stream integration passed: masked MP4, transparent WebM, 800x600 30 FPS 300 frames / 10 seconds, no raw disk spool.
- Windows-specific UI, compilation, live GPU/MF/QSV and latency not tested in this environment. Native GPU route is inherited, not newly verified. The first probe for a new configuration and optional quality enhancement remain intentional. Freehand overlay remains Win32 layered rendering, not a new GPU overlay.
- Acceptance: test Rectangle in both drag directions, Shift adjustment, source dropdown and Start, Freehand draw/release/Esc, audio, repeated captures (cache), and compare diagnostics.

# Validation report — Geo Instant Screen Capture v1.3.7

Baseline: Geo_Instant_Screen_Capture_Windows_v1.3.6.zip, SHA-256
`73fc08d65e694509a1a3c15db8379fdb866ce69708728b987f5b72f0fdff6c00`.
Extracted to a new directory; original archive and project not overwritten.

## Prior physical-machine evidence (user's diagnostic v1.1.0)
18 pass / 7 fail / 2 skip. Intel i5-1235U + Iris Xe, driver 31.0.101.4255,
D3D11 selected Intel adapter, oneVPL runtime 2.8, FFmpeg 7.1.1.
Strict D3D11/QSV direct mapping without VPP: 150/150 at native 30 FPS, 300/300
at native 60 FPS and 150/150 at 800x600. Encoder input video-memory evidence
and Intel runtime present; hardware evidence classifier did not label the
derived session as proven end-to-end GPU resident. Direct HEVC, VPP / scale_qsv
RGB conversion and explicit MF encoder probe failed. These are not test results
for the new application, and do not establish native Media Foundation compatibility.

## Executed on Linux (g++ 14.2.0, FFmpeg 7.1.6)
- Portable C++20 tests (core, audio, annotation, preferences, region selector,
  quality, capture compatibility, freehand, simulated Win32 macro compatibility,
  bounded stream queue): **10/10 PASS** using -O2 -Wall -Wextra -pthread.
- Existing actual-FFmpeg synthetic native-region MP4 and VP9 alpha (2 seconds,
  odd padding, 30 frames, exterior sentinel and decoded opacity): PASS.
- Existing quality integration: libx264, libx265, libaom-av1; 4:2:0 and 4:4:4,
  audio preservation/failure recovery, custom Fit/Fill/Stretch/Pad: PASS.
- New pipe integration with real FFmpeg CPU H.264: 102x100, 15 FPS, 2 seconds,
  exact 30 frames; exterior masked, optional VP9 WebM alpha from single immutable
  mask decoded correctly; no BGRA spool: PASS.
- New 10-second raw pipe simulation: 800x600, 30 FPS, exact 300 frames,
  FFprobe duration 10 seconds, H.264 compressed MP4 28,060 bytes for a static
  synthetic solid-color input (not a prediction of live capture bitrate),
  zero raw-frame disk files: PASS.
- ZIP CRC, manifest, source layout and build/version markers: verified during packaging.
- Windows-specific UCRT64 compilation, native D3D shader execution, DXGI pointer,
  native MF hardware/texture eligibility, PDH counters, WASAPI/DirectShow A/V,
  live capture and true endpoint-to-endpoint zero-copy: **NOT RUN**.
  This environment has no Windows desktop/compiler or available Intel Iris Xe.
  A separate explicit safe streaming build is included if the installed SDK
  cannot compile native GPU headers. It is not a GPU-surface claim.

## Windows acceptance checklist (perform on Geo's computer)
1. Extract separately. Run Reuse_FFmpeg_Dependencies.cmd. Confirm it reports the
   existing FFmpeg+FFprobe directory instead of copying/downloading by default.
2. Run Build_and_Run.cmd. Verify executable "v1.3.7" and test.bat. Send exact
   compiler diagnostics if it fails. Optional Build_Safe_Streaming.cmd excludes
   native GPU headers while preserving inference-free GDI/FFmpeg live recording.
3. Use Auto/Intel, Original bitrate mode, Native resolution, no audio, 30 FPS,
   10 seconds. Draw a concave shape around a moving test counter. Confirm
   first frame, no exterior desktop pixels, final MP4 plays, no .frames.bgra,
   exact frames and duration in FFprobe/log. Check the recorded chosen path.
   For the native candidate, require "native D3D11 masked GPU surface ->
   NV12 video processor -> hardware MFT" and proof of actual encoded output.
   An MF rejection should use QSV/CPU stream fallback automatically.
4. Repeat with High (CRF) preset, 60 FPS, cursor on, and cursor off. GPU readback
   / h264_qsv or GDI / h264_qsv is acceptable fallback; do not label it zero-copy.
   Test cursor color/invert shape and text-edge opacity. Compare latency, sampled
   memory, GPU engine names, repeated slots; quality modes can perform a second
   compressed encode and are not directly comparable to diagnostic default CQP.
5. Draw odd-size, negative-coordinate, multi-monitor, mixed scale and rotated
   selections; verify GDI fallback where needed. Make display layout changes
   during capture; capture must cancel safely rather than pick a new screen.
6. Exercise ESC, hotkey, Cancel during streaming and during finalization.
   No unverified/incomplete file should be reported as success.
7. Exercise all requested audio modes, AAC mux, Base64/clipboard, annotation
   masking, and WebM alpha (decode with libvpx-vp9), including custom background.
8. Simulate missing or unsupported GPU encoder with CPU selection, verify live
   pipe with libx264, and verify error if FFmpeg exits after capture starts.
   A committed encoder failure is not re-captured from a later desktop.
9. Compare Task Manager disk usage with old version using 10-second/30 FPS
   full-screen selection. Output files, audio, and logs still consume disk;
   there must be no duration-dependent raw-video file.
10. Return the .log file and exact compiler/encoder error if any. No private
    recording is necessary for basic compatibility analysis.

## Previous validation report (historical, not v1.3.7 acceptance instructions)

# Validation report — Geo Instant Screen Capture v1.3.6

Baseline: Geo_Instant_Screen_Capture_Windows_v1.3.5.zip (Library), SHA-256 `5606a6565ce98830b497b9b1305a91f6b16857ef8a8e161313c8adff10c4caea`.
Original archive was extracted into an independent working copy and was not overwritten.

## Executed results (Linux)
- Compiler: g++ (Debian 14.2.0-19) 14.2.0
- FFmpeg: ffmpeg version 7.1.6-0+deb13u1 Copyright (c) 2000-2026 the FFmpeg developers
- C++20 portable tests: nine suites, -O2 -Wall -Wextra -Werror -pedantic — PASS.
- Native-region real-encoder synthetic test (negative coordinates, concave freehand, sentinel exterior, 101×99 acquisition with 102×100 canvas, H.264 and VP9 alpha decoding) — PASS.
- Existing real FFmpeg quality integration (CPU H.264, HEVC, AV1; chroma 4:2:0/4:4:4; audio packet preservation, custom scaling, input options) — PASS.
- Actual Windows executable build / resource compiler / runtime: NOT TESTED. No Windows toolchain or Windows desktop in this Linux session.
- Live DMA/GPU/WASAPI, Windows DirectShow, DPI scaling, overlay and measured capture latency: NOT TESTED. Synthetic testing does not establish timing or live Windows compatibility.

## Windows acceptance checklist
On your Windows 10/11 machine, extract separately and run Build_and_Run.cmd with MSYS2 UCRT64. Run test.bat. Retain the prior app until acceptance.
1. Set Original preset and Native resolution; choose no audio, CPU, 10 seconds and 30 FPS. Select a high-contrast rectangle with distinct patterns just outside each boundary. Release; check actual decoded video (not scaled player viewport) matches the selected bounds. Repeat with odd 101×99 dimensions; expected 102×100 with one padded column/row, no exterior content.
2. Repeat at 100%, 125%, 150%, 175%, 200% display scaling; mixed-DPI multi-monitor layouts including left/top negative coordinates, different orientations and region spanning screens. Move display layout mid-recording; native path must cancel safely.
3. Test Rectangle release-to-record and Shift+release, all eight handles, Capture, Capture + Copy, Select Only, cancel and ESC. Test selecting the previous rectangle from the source list. Check the diagnostic line "First frame after confirmation (ms)" and repeated-slot count. Capture a rapidly changing counter to confirm visible first-frame timing; no trial capture should run before native video.
4. Test Freehand concave shapes, crossing paths (even-odd rule), reversed direction, border/cursor clipping, tiny selection, ESC, and non-black solid background. Examine first and final frames (exterior must contain no outside desktop content). Repeat at odd bounding sizes. For optional WebM, inspect actual alpha in Chrome or a compatible editor; ensure MP4 still plays and is used for clipboard.
5. Test 15/24/30/60 FPS, 10/30/60-second duration as disk allows. Monitor temporary spool size and removal on success and cancellation. Test insufficient free disk error and confirm no partial MP4 reported as success. Compare live/repeated frame counts.
6. Test WASAPI system, mic, both, DirectShow and silent modes. Compare a visible clap or counter with audio; use log to diagnose audio startup silence and DirectShow approximate alignment. Check AAC MP4 and Opus WebM.
7. Test GPU/CPU fallback with unavailable hardware encoder. Confirm fallback encodes identical buffered frames, not a new live session. Test all quality presets plus enhancement cancellation and original retention. Test existing annotation shortcuts and Base64/clipboard/export modes.
8. Test whole desktop, monitor and window sources (legacy paths) to ensure prior recording behavior is preserved. Check settings restore including freehand color/alpha and old rectangle, no saved freehand polygon silently becomes an unmasked rectangle.
9. If failure occurs, return the exact build error or diagnostic log. Never share private recorded content or sensitive local paths unless needed.

## Test output
```
=== core ===
Core tests passed
=== audio ===
Audio WAV, gap/overlap repair, mode and mux-argument tests passed
=== preferences ===
Settings tests passed: all fields, Unicode paths, percent and equals, recovery defaults, region validation, atomic replacement, failed-write preservation, and disk readback.
=== annotation ===
Annotation tests passed: pen, arrow, rectangle, ellipse, highlighter, alpha, clipping, undo, clear, and cursor ring.
=== region_selector ===
Region selector tests passed: options, normalization, 8-handle resize, edge crossing, minimum size, move/clamp, hit-testing, toolbar/label layout, multi-monitor negative coords, keyboard adjustments, capture-loss recovery, restore, and state machine.
=== quality ===
Quality tests passed: legacy compatibility, capture/encoder arguments, output dimensions, codec fallbacks, validation, progress and preferences.
=== win32_macro ===
Quality tests passed: legacy compatibility, capture/encoder arguments, output dimensions, codec fallbacks, validation, progress and preferences.
=== capture_compat ===
Capture compatibility and custom scaling tests passed.
=== freehand ===
Freehand geometry, physical bounds, masking, pad and raw encoder arguments PASS

PASS actual H.264 encoder, odd-size padding, 30 frames, exact duration, masked exterior sentinel
PASS actual VP9 WebM transparency, decoded interior/exterior and odd padding alpha

PASS libx264 4:2:0 1920x1080 1251378 bytes
PASS libx264 4:4:4 160x90 87977 bytes
PASS libx265 4:2:0 160x90 105310 bytes
PASS libx265 4:4:4 160x90 110510 bytes
PASS libaom-av1 4:2:0 160x90 82825 bytes
PASS libaom-av1 4:4:4 160x90 113872 bytes
PASS silent source, wrong audio expectations rejected, failed encode retains source, source SHA-256 unchanged and audio packet hashes preserved.
PASS capture output chain synthetic input 0 0
PASS capture output chain synthetic input 0 1
PASS capture output chain synthetic input 1 0
PASS capture output chain synthetic input 1 1
PASS custom Fit 320x180
PASS custom Fill 320x240
PASS custom Stretch 320x240
PASS custom Pad 320x240

```

---

## Previous release report (archived, not current validation)

# Validation report — Geo Instant Screen Capture v1.3.5

Source: Library v1.3.4 ZIP SHA-256
`61b8f36f28f1c58193bd5193a36a2f9e775d598b62ad2a16186142d91d49a8ca`.

The user's actual FFmpeg log reported an input-scope failure on
`thread_queue_size` for both h264_qsv and libx264. Source inspection established
that the option was already before -i desktop. This release omits the option
from every input group (including DirectShow) and uses default FFmpeg queues.
No exact installed Windows FFmpeg version was supplied; the application now logs
the actual executable, version, capabilities, commands, exit codes and timings.

| Check | Result | Scope |
| --- | --- | --- |
| Eight C++ regression suites | PASS | Linux GCC 14.2.0 C++20 -O2 -Wall -Wextra -Werror -pedantic |
| Capture input/output grouping, no thread_queue_size, optional probe hints, encoder listing and input-error classification | PASS | Production command builders, synthetic log strings |
| Custom Fit, Fill, Stretch, Pad dimensions and preferences | PASS | Production math/filter graph and serialization |
| Actual FFmpeg H.264, HEVC, AV1 4:2:0 and 4:4:4; audio packet hashes and source integrity | PASS | CPU FFmpeg 7.1.6 + ffprobe |
| Actual FFmpeg video-only and A/V capture output commands, optional hints on/off | PASS | Linux lavfi substituted for Windows-only device inputs; actual production output options |
| Actual custom scaling output dimensions and full decode | PASS | Source 160x90, target 320x240; Fit 320x180, other modes 320x240 |
| Windows resource compilation, UCRT64 native build, settings UI and live gdigrab/DirectShow input probes | UNTESTED | No Windows compiler/runtime in development environment |
| Live QSV, NVENC, AMF and full WASAPI/clipboard workflow | UNTESTED | Requires user hardware and installed Windows FFmpeg |
| FFmpeg build with reported thread_queue_size input rejection | UNTESTED | Exact user binary unavailable; incompatible argument removed |

The portable validation does not imply actual Windows device or GPU success.
No stale/precompiled EXE is shipped; use existing Windows MSYS2 UCRT64 compiler.
No AI or new runtime dependencies. Preflight may add setup time. Logs contain local
paths and selected device names; review before sharing.

### Actual test output

```
=== annotation_test ===
Annotation tests passed: pen, arrow, rectangle, ellipse, highlighter, alpha, clipping, undo, clear, and cursor ring.
=== audio_test ===
Audio WAV, gap/overlap repair, mode and mux-argument tests passed
=== capture_compat_test ===
Capture compatibility and custom scaling tests passed.
=== core_test ===
Core tests passed
=== preferences_test ===
Settings tests passed: all fields, Unicode paths, percent and equals, recovery defaults, region validation, atomic replacement, failed-write preservation, and disk readback.
=== quality_test ===
Quality tests passed: legacy compatibility, capture/encoder arguments, output dimensions, codec fallbacks, validation, progress and preferences.
=== region_selector_test ===
Region selector tests passed: options, normalization, 8-handle resize, edge crossing, minimum size, move/clamp, hit-testing, toolbar/label layout, multi-monitor negative coords, keyboard adjustments, capture-loss recovery, restore, and state machine.
=== win32_macro_test ===
Quality tests passed: legacy compatibility, capture/encoder arguments, output dimensions, codec fallbacks, validation, progress and preferences.
PASS libx264 4:2:0 1920x1080 1251378 bytes
PASS libx264 4:4:4 160x90 87977 bytes
PASS libx265 4:2:0 160x90 105310 bytes
PASS libx265 4:4:4 160x90 110510 bytes
PASS libaom-av1 4:2:0 160x90 82825 bytes
PASS libaom-av1 4:4:4 160x90 113872 bytes
PASS silent source, wrong audio expectations rejected, failed encode retains source, source SHA-256 unchanged and audio packet hashes preserved.
PASS capture output chain synthetic input 0 0
PASS capture output chain synthetic input 0 1
PASS capture output chain synthetic input 1 0
PASS capture output chain synthetic input 1 1
PASS custom Fit 320x180
PASS custom Fill 320x240
PASS custom Stretch 320x240
PASS custom Pad 320x240
```

### Windows acceptance

1. Back up stable folder and settings.ini; extract this ZIP separately. Copy only
   existing FFmpeg/FFprobe binaries and matching DLLs if not on PATH.
2. Double-click Build_and_Run.cmd. Confirm v1.3.5, run test.bat.
3. Select small region, H.264, High quality, native output, 30 FPS and CPU encoder.
   Confirm the local FFmpeg capability checks and live capture preflights complete,
   then record 10 seconds. Verify source and enhanced MP4 playback and audio.
4. Repeat with Auto/Intel QSV. If failure, open Diagnostic log and report version,
   exact command, stage and exit code. No thread_queue_size should appear in a
   capture command.
5. Test Original mode, DirectShow (if configured), and WASAPI loopback/microphone.
6. Select custom 320x240 and test Fit, Fill, Stretch and Pad. For a 160x90 source,
   Fit yields 320x180 while other modes yield exact 320x240. Compare content
   proportions; Pad must show black bars; Fill must crop; Stretch may distort.
7. Test Capture + Copy, original preservation, cancel during preflight/recording/
   enhancement, and clipboard/playback. The receiving application controls pasted
   display size independently of file resolution.

## Historical v1.3.4 report

# Validation report — Geo Instant Screen Capture v1.3.4

## Corrective release

Source: verified Library v1.3.3 ZIP, SHA-256
`19ee5dbd52dc5c93e1f42a37596334752d22fb256e14b55766b8375a7ab47968`.

User's actual Windows UCRT64 v1.3.3 build failed on `near` in `quality.hpp:86`.
The diagnostic also reported misleading indentation in the two independent WASAPI
file existence and size checks in `main.cpp`. No changes were made to validation
thresholds, encoding, recording, settings schema or offline dependencies.

| Check | Result | Evidence / limitations |
| --- | --- | --- |
| Negative-control compiler test on original quality.hpp with legacy macros | EXPECTED FAIL | Same expected unqualified-id before = token |
| Corrected quality header with legacy macros in scope | PASS | GCC 14.2.0, Linux simulated Win32 macros; no macro undef workaround |
| All seven C++ suites | PASS | GCC 14.2.0, C++20, -O2 -Wall -Wextra -Werror -pedantic |
| FFmpeg six codec/chroma integration combinations and audio packet hash comparison | PASS | Actual FFmpeg 7.1.6 CPU encoding and full decode |
| Invalid encode path, audio expectations, source integrity | PASS | Actual FFmpeg integration test |
| Static audit for legacy near/far/small/interface/IN/OUT/OPTIONAL name collisions | PASS | Renamed near lambda and small font identifier; remaining occurrences are comments/string literals; NOMINMAX already set before Win32 headers |
| WASAPI independent checks | SOURCE FIX | Braces and separate lines; ordering, predicates and messages unchanged |
| Production project modules / offline dependency files | PASS | Byte comparison with original ZIP; all except main.cpp, quality.hpp and version resource unchanged |
| On Windows: real SDK-header macro test, resource compile, link, EXE launch | UNTESTED | No MinGW Windows toolchain or Windows runtime available in this environment |
| Windows live screen capture, settings dialog, WASAPI, NVENC/QSV/AMF, clipboard and cancel | UNTESTED | Requires user's Windows environment |

The macro simulation is a regression test for the reported compiler failure, not a
substitute for a complete Windows build. New test.bat target uses actual Windows
headers on Windows and reuses the complete quality suite under legacy macros.

### Negative control (expected error on old source)

```
In file included from tests/quality_test.cpp:1,
                 from tests/win32_macro_test.cpp:59:
tests/../src/quality.hpp: In function ‘bool geo::quality::validOutput(const geo::ProbeSummary&, int, bool, std::string, int, int, int, bool)’:
tests/../src/quality.hpp:86:14: error: expected unqualified-id before ‘=’ token
   86 |     auto near=[&](double seconds){return std::isfinite(seconds)&&std::abs(seconds-duration)<=0.35;};
      |              ^
```

### Actual v1.3.4 test execution

```
=== annotation_test ===
Annotation tests passed: pen, arrow, rectangle, ellipse, highlighter, alpha, clipping, undo, clear, and cursor ring.
=== audio_test ===
Audio WAV, gap/overlap repair, mode and mux-argument tests passed
=== core_test ===
Core tests passed
=== preferences_test ===
Settings tests passed: all fields, Unicode paths, percent and equals, recovery defaults, region validation, atomic replacement, failed-write preservation, and disk readback.
=== quality_test ===
Quality tests passed: legacy compatibility, capture/encoder arguments, output dimensions, codec fallbacks, validation, progress and preferences.
=== region_selector_test ===
Region selector tests passed: options, normalization, 8-handle resize, edge crossing, minimum size, move/clamp, hit-testing, toolbar/label layout, multi-monitor negative coords, keyboard adjustments, capture-loss recovery, restore, and state machine.
=== win32_macro_test ===
Quality tests passed: legacy compatibility, capture/encoder arguments, output dimensions, codec fallbacks, validation, progress and preferences.
PASS libx264 4:2:0 1920x1080 1251378 bytes
PASS libx264 4:4:4 160x90 87977 bytes
PASS libx265 4:2:0 160x90 105310 bytes
PASS libx265 4:4:4 160x90 110510 bytes
PASS libaom-av1 4:2:0 160x90 82825 bytes
PASS libaom-av1 4:4:4 160x90 113872 bytes
PASS silent source, wrong audio expectations rejected, failed encode retains source, source SHA-256 unchanged and audio packet hashes preserved.
```

### Native verification

Keep v1.3.2/v1.3.3 backed up; extract separately, use existing offline tools/dlls
or PATH, double-click Build_and_Run.cmd. Expect header v1.3.4. Run test.bat to
exercise all seven suites, including actual Windows-header compatibility.
If any native build/runtime error remains, record the full console output.
No precompiled executable is shipped because native compilation could not be
performed here. No downloads or new runtime dependencies are required if the
existing compiler, FFmpeg and FFprobe are available.

## Historical v1.3.3 report

# Validation report — Geo Instant Screen Capture v1.3.3

## Actual execution in development environment

| Check | Environment | Result |
| --- | --- | --- |
| Existing 5 portable suites: annotation, audio, core, preferences, region selector | Linux GCC 14.2.0 C++20, -O2 -Wall -Wextra -Werror -pedantic | PASS |
| New quality suite: legacy compatibility, source CRF / encoder args, candidate order and CPU fallback plan, fit dimensions including portrait and odd sizes, optional and adaptive filters, chroma, metadata rejection, progress parser, preferences persistence | Same | PASS |
| H.264 4:2:0, 2-second synthetic source, actual Lanczos fit to 1920x1080 with AAC | FFmpeg 7.1.6 libx264, production-generated args, FFprobe and full decode | PASS |
| H.264 / HEVC / AV1, 4:2:0 and 4:4:4 | FFmpeg 7.1.6 CPU encoders libx264, libx265, libaom-av1; metadata + full decode | PASS (all six codec/chroma cases) |
| Exact audio packet SHA-256 hashes preserved in enhanced outputs | FFprobe show_packets / show_data_hash | PASS |
| Silent MP4 no audio, incorrect expected dimensions/audio rejected, invalid output destination fails without changing source | Actual FFmpeg / FFprobe, production validator | PASS |
| Source SHA-256 unchanged by actual FFmpeg enhancement attempts | Python hashlib | PASS |
| Existing selector, annotation, WASAPI, preference store, installer, icon and prior unit test source files | Byte comparison against supplied v1.3.2 ZIP | PASS, unchanged |
| Windows Win32 resource compilation, UCRT64 native build and executable launch | Windows toolchain unavailable in current environment | UNTESTED |
| Actual Windows screen recording (gdigrab), mouse selector controls, WASAPI/DShow, quality settings UI, progress/cancel, clipboard/HTML sidecar behavior | Requires user's Windows 10/11 environment | UNTESTED |
| Real NVIDIA NVENC / Intel QSV / AMD AMF execution | Requires compatible Windows GPU / driver / FFmpeg build | UNTESTED |
| Windows application-level original retention / fallback / cancellation | Requires native runtime; source policy and portable component tests reviewed | UNTESTED |
| Comparative visual quality/performance on user's desktop | Requires actual screen recording | UNTESTED |

No Windows binary is included. The previous v1.3.2 executable was intentionally excluded.
A new runnable executable is produced using Build_and_Run.cmd on Windows. Linux test results
are not a claim of successful native Windows compilation or interactive operation.

### Actual portable test output

```
Annotation tests passed: pen, arrow, rectangle, ellipse, highlighter, alpha, clipping, undo, clear, and cursor ring.
Audio WAV, gap/overlap repair, mode and mux-argument tests passed
Core tests passed
Settings tests passed: all fields, Unicode paths, percent and equals, recovery defaults, region validation, atomic replacement, failed-write preservation, and disk readback.
Quality tests passed: legacy compatibility, capture/encoder arguments, output dimensions, codec fallbacks, validation, progress and preferences.
Region selector tests passed: options, normalization, 8-handle resize, edge crossing, minimum size, move/clamp, hit-testing, toolbar/label layout, multi-monitor negative coords, keyboard adjustments, capture-loss recovery, restore, and state machine.
PASS libx264 4:2:0 1920x1080 1251378 bytes
PASS libx264 4:4:4 160x90 87977 bytes
PASS libx265 4:2:0 160x90 105310 bytes
PASS libx265 4:4:4 160x90 110510 bytes
PASS libaom-av1 4:2:0 160x90 82825 bytes
PASS libaom-av1 4:4:4 160x90 113872 bytes
PASS silent source, wrong audio expectations rejected, failed encode retains source, source SHA-256 unchanged and audio packet hashes preserved.
```

### Reproduce locally

Windows: run test.bat with existing MSYS2 UCRT64 compiler. Run Build_and_Run.cmd to build v1.3.3.
Optional portable integration: Python 3 with FFmpeg, FFprobe and a C++20 compiler on PATH:

```
python tests/quality_ffmpeg_integration.py
```

The integration script uses synthetic video and tone, not an actual screen capture.
It calls production enhancement argument construction and output validation code.
Actual GPU and Windows process/UI handling remain to be confirmed.

### Windows acceptance checklist

1. Back up the stable folder and user settings.ini; extract new ZIP separately.
2. Copy only existing local FFmpeg/FFprobe and their DLLs if they are not on PATH. Do not overwrite dependencies.
3. Double-click Build_and_Run.cmd; confirm header v1.3.3. Run test.bat; all six suites must pass.
4. Test Original mode at previous resolution and bitrate; compare old recording and audio.
5. Choose High with native output, 30 FPS, H.264, Light sharpening, Keep original checked.
   Record the 10-second test-pattern example and verify both source and enhanced MP4 play.
6. Confirm output dimensions, codec, pixel format, bitrate and audio in Diagnostic log;
   compare the text clarity and file sizes to v1.3.2.
7. Test Balanced and Ultra, a small region, optional 1080p/1440p/4K fit, color and denoise.
8. Test CPU encoder, available GPU encoder(s), unsupported requested GPU/codec fallback,
   4:4:4, optional HEVC and AV1 playback, and different audio modes.
9. During enhancement cancel through Cancel or global shortcut. Original should stay,
   no incomplete enhanced MP4 should be published and automatic exports should not run.
10. Disable Keep original; ensure the source is removed only after successful validated output.
11. Test Capture + Copy and all previous selection controls, dragging, resize, cursor/annotation,
    multi-monitor, negative coordinates, DPI and settings persistence. Test all output modes;
    for large clips use MP4 file mode or Hybrid (file-only fallback above the Base64 safety limit).
12. Check diagnostic log for codec fallback and validation stages, and compare CPU/GPU/disk load.
    If anything regresses, use Original mode or return to the untouched v1.3.2 folder.

## Historical v1.3.2 report (supplied baseline, not new execution)

# Validation report — v1.3.2 Selector Button Event Recovery & Capture Sync

## v1.3.2 status summary (PASS / FAIL / UNTESTED)

| Check | Environment | Result |
| --- | --- | --- |
| `tests/region_selector_test.cpp` (incl. old v1.3.1 bug repro, production `PointerEventCoordinator` sync `onCaptureChanged` across all 4 buttons, toolbar gap, diff-button release, external loss, acquire fail, duplicate up, terminal reentrancy, final move/resize pos) | Linux GCC 12.2.0 `-std=c++20 -O2 -Wall -Wextra -Werror -pedantic` | PASS |
| `tests/core_test.cpp` (QSV `nv12`, NVENC skip/order, `gdigrab` probesize, FFprobe parser, video-only vs H.264+AAC) | Linux GCC 12.2.0 | PASS |
| `tests/preferences_test.cpp` (incl. `selector_*` & backward compat) | Linux GCC 12.2.0 | PASS |
| `tests/audio_test.cpp` | Linux GCC 12.2.0 | PASS |
| `tests/annotation_test.cpp` | Linux GCC 12.2.0 | PASS |
| Static checks (manifest XML, brace balance, `GeoRegionSelectorV132`, coordinator wiring) | Python static check | PASS |
| Native Windows compilation (`D:\msys64\ucrt64\bin\g++.exe` + `windres.exe`) | Requires Windows 10/11 x64 | UNTESTED |
| Live Windows mouse clicks on all 4 visible toolbar buttons (**Capture**, **Capture + Copy**, **Select Only**, **Cancel**), dragging, 8-handle resize, 100/125/150/200% DPI, negative coords, Alt+Tab, external capture steal | Requires Windows 10/11 x64 | UNTESTED |
| Live FFmpeg/FFprobe recording (H.264 + AAC when audio enabled, QSV `nv12`, NVENC skip, selector exclusion) | Requires Windows 10/11 x64 | UNTESTED |

### Windows acceptance checklist (v1.3.2)
1. Run `build.bat` and `test.bat` with `D:\msys64\ucrt64\bin\g++.exe`; verify all 5 test executables pass.
2. For each of the 4 buttons (**Capture**, **Capture + Copy**, **Select Only**, **Cancel**): open selector, create a fresh selection, drag and resize it, hover/press/release at the button's visible center, and confirm immediate response and downstream action.
3. Test clicking the gap between buttons (selection must stay intact), pressing one button and releasing on another (no action), releasing outside (no action), Alt+Tab / stolen capture (cancels pending gesture cleanly), and `Esc`/`Enter`/`Ctrl+Enter`/`Ctrl+Shift+Enter`.
4. Test at 100%, 125%, 150%, and 200% DPI and on a secondary monitor with negative coordinates.
5. Enable `selector_debug_mode=1` in `%LOCALAPPDATA%\GeoInstantScreenCapture\settings.ini` if diagnosing any issue; verify log shows `LBUTTONDOWN Selected->ButtonPressed`, `LBUTTONUP ButtonPressed->Confirming/Cancelled`, `releaseOwnedCaptureSafely`, `CAPTURECHANGED ignored`, and `finishWith` exactly once.

# Validation report — v1.3.1 Interactive Selector Recovery & Encoder Stability

## v1.3.1 status summary (PASS / FAIL / UNTESTED)

| Check | Environment | Result |
| --- | --- | --- |
| `tests/core_test.cpp` (QSV `nv12`, NVENC skip, `gdigrab` probesize, FFprobe parser, video-only vs H.264+AAC) | Linux GCC 12.2.0 `-std=c++20 -O2 -Wall -Wextra -Werror -pedantic` | PASS |
| `tests/region_selector_test.cpp` (8 handles, move/clamp, `State::ButtonPressed`, release-off cancel, single dispatch, capture-loss recovery, negative coords) | Linux GCC 12.2.0 | PASS |
| `tests/preferences_test.cpp` (incl. `selector_debug_mode`/`selector_debug_visual`, v1.2.0/v1.3.0 backward compat) | Linux GCC 12.2.0 | PASS |
| `tests/audio_test.cpp` | Linux GCC 12.2.0 | PASS |
| `tests/annotation_test.cpp` | Linux GCC 12.2.0 | PASS |
| Static checks (manifest XML, brace balance, `alpha=1` hit-test pixel, `WM_NCHITTEST`/`WM_MOUSEACTIVATE`/`WM_CANCELMODE`/`WM_NCDESTROY`) | Python static check | PASS |
| Windows compilation (`D:\msys64\ucrt64\bin\g++.exe` + `windres.exe`) | Requires Windows 10/11 x64 | UNTESTED |
| Live selector mouse drag, 8-handle resize, toolbar button clicks (**Capture**, **Capture + Copy**, **Select Only**, **Cancel**) | Requires Windows 10/11 x64 | UNTESTED |
| Live NVENC skip, Intel QSV `nv12` recording, `gdigrab` warning check, WASAPI AAC stream verification | Requires Windows 10/11 x64 | UNTESTED |

# Validation report — v1.3.0 Advanced Interactive Region Selector

## v1.3.0 automated tests & static checks (Linux preparation environment)

Executed with `g++ (Debian 12.2.0-14+deb12u1)` using `-std=c++20 -O2 -Wall -Wextra -Werror -pedantic`:

| Suite | Scope | Result |
| --- | --- | --- |
| `tests/region_selector_test.cpp` | Options, hex colors, 4-direction normalization, all 8 resize handles, edge crossing, 32×32 minimum size, move/clamp, hit-testing, toolbar/label repositioning, multi-monitor negative coords, keyboard move/resize, capture-loss recovery, last-selection restore, display-change handling, state machine | PASS |
| `tests/preferences_test.cpp` | Full round-trip including v1.3.0 `selector_*` keys, invalid value recovery, v1.2.0 partial `settings.ini` backward compatibility, Unicode paths, atomic write | PASS |
| `tests/core_test.cpp` | Base64, data URL, CF_HTML offsets, quoting, aspect ratio, capture & mux args | PASS |
| `tests/audio_test.cpp` | Streaming WAV writer, timestamp gap fill / overlap trim, audio modes | PASS |
| `tests/annotation_test.cpp` | Premultiplied BGRA raster, pen, arrow, box, ellipse, highlighter, undo, clear, cursor ring | PASS |
| Static checks | `assets/app.manifest` XML parse, brace balance across all modified/new C++ files, removal of stale `regionProc`/`g.overlay` references in `src/main.cpp` | PASS |

**Not executed in this environment (require Windows 10/11 x64 + MSYS2 UCRT64 GCC):**
- Native Windows compilation (`D:\msys64\ucrt64\bin\g++.exe` and `windres.exe`).
- Reference MP4 frame-by-frame comparison (no reference MP4 file was attached to this session).
- Live `UpdateLayeredWindow` per-pixel alpha rendering, flicker check, cursor shapes, hover/pressed button rendering.
- Multi-monitor mixed-DPI scaling (100%–200%) and live `WM_DISPLAYCHANGE` / `WM_CAPTURECHANGED` events.
- End-to-end `gdigrab` exclusion of selector chrome, WASAPI audio capture, annotation overlay during recording, and Win32 clipboard copy via **Capture + Copy**.

### Windows acceptance checklist (v1.3.0)

1. Run `build.bat` (with `D:\msys64\ucrt64\bin\g++.exe`) and `test.bat` — verify all 5 test executables pass.
2. Click **Select region**: confirm main window minimizes, surrounding desktop dims, and selection stays active after releasing the mouse.
3. Test dragging in reverse (bottom-right to top-left), dragging all 8 resize handles, crossing edges (opposite edge stays anchored, min `32 × 32` px), and dragging inside the rectangle to move it.
4. Verify live dimension pill updates continuously and flips below when touching the top edge.
5. Verify floating toolbar flips above when touching the bottom edge and test **Capture**, **Capture + Copy**, **Select Only**, and **Cancel**.
6. Verify keyboard controls: `Esc`, `Enter`, `Ctrl+Enter`, `Ctrl+Shift+Enter`, `Arrow`, `Shift+Arrow`, `Alt+Arrow`, `Alt+Shift+Arrow`.
7. Verify recorded MP4 excludes selector border/handles/toolbar and preserves existing audio, annotation, Base64, and clipboard behavior.
8. Test on a multi-monitor setup with negative coordinates and mixed DPI scaling (100%/125%/150%/175%/200%).
9. Upgrade over an existing v1.2.0 `settings.ini` and confirm all prior preferences remain intact.

# Validation report — v1.2.0 Screen Annotation & Cursor Studio

## v1.2.0 annotation regression validation

Executed in the Linux preparation environment with strict GCC C++20 warnings:

- Portable premultiplied BGRA raster, transparency, input-mode background alpha, pen, arrow geometry, rectangle and ellipse outlines: PASS.
- Highlighter stays translucent even where adjacent segments overlap; clipping at capture boundaries: PASS.
- Cursor ring geometry, drawing history, undo, clear, option normalization: PASS.
- Annotation option persistence and compatibility with earlier settings schema: PASS.
- Existing portable core, audio and persistent-settings regression suites: PASS.

No native Windows compiler, desktop or GPU was available in this environment. The native layered-window rendering, mouse hit testing, global shortcut registration, actual gdigrab capture of layered windows, and Win32 toolbar require verification on Windows. No precompiled EXE is included.

### Windows acceptance test for annotation

1. Run build.bat and test.bat. Confirm the four regression test executables pass.
2. Enable Annotation tools and Cursor highlight. Use a 30-second capture and play sound if audio recording is enabled.
3. Confirm the toolbar appears, the yellow halo follows the pointer, and ordinary web clicks work in Mouse mode. Verify click rings.
4. Pick Pen, Arrow, Box, Ellipse and Marker. Drag each on the captured screen. Change color, stroke width and halo radius. Right-click to return to Mouse and click a webpage element.
5. Test Undo, Clear, the drawing and Mouse hotkeys, show/hide toolbar, and toggling cursor halo. If any hotkey conflicts, use toolbar buttons.
6. Play the saved MP4 and confirm shapes, cursor halo, and click rings appear at the expected positions. Also inspect the HTML preview with audio. Move or hide the toolbar if it appears in your output.
7. Test a custom capture region and a secondary monitor with a negative coordinate; verify markings align with screen pixels.
8. Cancel while drawing: all overlays, shortcuts and mouse interception must immediately cease. Repeat a successful recording and inspect cleanup.
9. Restart the app and verify the v1.1.1 output-folder and all existing settings still persist, including the newly added annotation options. If a layered-window display or allocation error occurs, recording should continue with a warning rather than losing the original MP4.

## v1.1.1 settings regression validation

Executed in the Linux preparation environment:

- Complete preference serialization/deserialization round trip, including every supported audio, video, clipboard and output option: PASS.
- Output folder with Windows-style backslashes, Unicode characters, spaces, percentages and equals signs: PASS.
- CR/LF and percent escaping, missing fields, unsupported schema, validation of numbers and custom regions, and ignored NUL-containing output paths: PASS.
- Initial disk write, loading values from disk, replacing the settings file with a second distinct output folder and audio/duration values, and reading those values back: PASS.
- Oversized write rejected without changing the previous file; no leftover temporary files after successful writes: PASS.
- Previous C++ core and audio regression suites, compiled with strict GCC warnings: PASS.

The portable regression exercised the POSIX atomic rename implementation. The Windows native CreateFileW / FlushFileBuffers / MoveFileExW implementation is included and is exercised by test.bat on Windows, but was not compiled or run here. Native UI event delivery and actual application close/relaunch still need target Windows testing.

### Windows persistence acceptance test

1. Build with build.bat; run test.bat (all three test executables).
2. Launch the app. Choose a different existing output folder with Browse; set duration 15, 60 FPS, 1080p, a different bitrate, audio mode, clipboard format and checkboxes.
3. Wait for "Settings saved". Open Format help to see the resolved settings file; verify it exists in Local AppData.
4. Close normally without recording. Reopen from run.bat; verify all values, especially the output folder, are restored.
5. Change the folder by typing, immediately close the app, then reopen; verify the new path persists.
6. Save a custom region and restart. Test an unavailable monitor or window: the source must require selection rather than switch to the full desktop.
7. Choose a DirectShow device, scan again, and ensure the previous name remains; restart and verify it was saved.
8. Rebuild or extract the app in a new directory and confirm the same saved settings are restored.

## Prior v1.1.0 audio/UI validation (Linux preparation environment)

| Check | Result |
| --- | --- |
| GCC C++20 core tests (-Wall -Wextra -Werror -pedantic) | PASS |
| Base64 binary/padding, data URL, CF_HTML offsets, Windows command quoting, aspect ratio and capture args | PASS |
| Streaming WAV writer, timestamp gap fill / overlap trim, silence padding and RIFF header | PASS |
| Synthetic stereo WAVEFORMATEXTENSIBLE float32 48 kHz decoded by FFmpeg | PASS |
| One-source WAV to AAC mux, retaining original H.264 video | PASS |
| Two-source WAV mix to stereo AAC, retaining original H.264 video | PASS |
| 10.000-second H.264 video and 10.000-second stereo AAC audio, verified by FFprobe | PASS |
| FFmpeg signal measurement on mixed audio (max -15.5 dBFS) | PASS |
| Silent audio signal detection (max -91 dBFS in synthetic silence fixture) | PASS |
| Embedded MP4 Base64 decoded to original video/audio bytes | PASS |
| MP4 faststart (moov atom before mdat) | PASS |
| Icon PNG and seven ICO sizes, manifest XML | PASS |

FFmpeg 7.1.6 generated the source video and performed the exact mux arguments emitted by the portable C++ implementation. Both WAV sources were synthetic tones from the streaming writer; this was not a real Windows system/microphone recording.

Mixed test video: 1,091,620 bytes. SHA-256: 29830388f0a86334313ac3180ac418f492599c2d5665777c12972a65ab82961e.
The self-contained fixture is examples/10_second_audio_demo.html. Browser playback may require clicking Play. The original silent test pattern remains included.

## Native Windows acceptance tests (pending)

A Windows compiler, native Windows desktop, sound card, playback endpoint and microphone were not available in the preparation environment. Win32 GUI, resource compilation/linking, native WASAPI endpoint capture, actual device switching, desktop/audio synchronization and native clipboard behavior are unverified on real Windows. No precompiled EXE is included.

1. Extract into a new folder on Windows 10/11 x64. Run build.bat with UCRT64 GCC and windres. Check that the executable and taskbar have the custom icon.
2. Run test.bat; core and audio regression tests should pass.
3. Open examples/10_second_audio_demo.html in Chrome and listen after clicking Play.
4. Play a non-protected video or test tone through the current default Windows playback endpoint. Select System audio, CPU encoder, 10 seconds, press Start. Verify MP4 audio waveform/audible sound, FFprobe log AAC/H.264 streams and duration, and HTML preview playback.
5. Select Microphone only, speak clearly; verify the captured audio. Check Windows default input and microphone privacy settings if needed.
6. Select System audio + microphone. Play a clip and speak; verify both are audible in the stereo mix and check sync. Deliberately mute one source and confirm the source-level warning.
7. Record with no playback audio; verify quiet-signal warning. Confirm No audio mode makes a video-only MP4 intentionally.
8. Select DirectShow mode; scan and test a valid device.
9. Test capture cancellation, multi-monitor region capture, GPU fallback, all six clipboard formats, and screen-only recovery on intentional native audio failure.
10. Confirm temporary WASAPI WAV files are removed after a normal completion, failure, or cancellation.

The native audio clock is aligned to FFmpeg process launch rather than the actual timestamp of its first captured desktop frame. Real-world A/V sync is approximate and must be checked on the target machine.
