# Geo Instant Screen Capture
**Smart Interior Mask Filling & Original Adjustable Rectangle Restoration Edition v1.4.0**  
Developer: Geovanne Navalta • Target: Windows 10/11 x64 • Native C++20 / Win32 • Offline recording


## v1.4.0 — Start here

### Update / run (Windows 10/11, x64)
1. Extract the full ZIP into a **new folder**. Keep v1.3.9 as backup. The application source, existing icons, HTML examples, audio, quality processing, settings and clipboard functionality are included. No obsolete EXE, FFmpeg binaries, or build outputs are bundled.
2. Double-click **Reuse_FFmpeg_Dependencies.cmd**. It searches the established D:\Apps FFmpeg 7.1.1 location, current/previous tools folders and PATH, validates both ffmpeg and ffprobe, and records the existing directory in tools/ffmpeg-location.txt without copying large files. You may give it an old folder or ffmpeg.exe path. To make a separate verified copy of the EXE pair and adjacent DLLs, run `Reuse_FFmpeg_Dependencies.cmd --copy "D:\old app\tools"`. No driver installation, network download or machine PATH modification is needed. The original dependencies stay intact.
3. Double-click **Build_and_Run.cmd**. It compiles the source with the existing MSYS2 UCRT64 GCC / MinGW-w64 and launches the app. The Windows SDK import libraries for D3D11, DXGI, D3DCompiler, Media Foundation, PDH and PSAPI come from the UCRT64 toolchain; no separate oneVPL SDK is needed for the fallback because your FFmpeg includes oneVPL. If compile fails, save the exact compiler output. **Build_Safe_Streaming.cmd** is an optional explicit recovery build with only the GDI/FFmpeg streaming pipeline; native GPU surface code is disabled, not silently advertised. Existing settings are reused.
4. Double-click **test.bat** for 12 C++ regression suites. Optional Python integrations: `python tests/stream_ffmpeg_integration.py` and the previous synthetic quality/native tests (require FFmpeg and FFprobe on PATH). See TEST_REPORT.md for Windows acceptance.

### Smart Brush auto-fill and original adjustable Rectangle
- **Rectangle**: drag a selection and release the mouse. It stays adjustable. Drag its interior to move; drag any of its eight handles to resize. No Shift key is needed for adjustment. Click **Capture** (record) or press **Enter** when ready. Ctrl+Shift+Enter or Capture + Copy requests clipboard copy. Select Only saves the custom region without recording; Cancel/Esc cancels. Arrow keys move, Alt+arrows resize, Shift+arrows use larger steps. An existing restore-last preference is respected; holding Shift while opening Rectangle additionally restores the previous custom rectangle when available. Source dropdown, Refresh, Start and Ctrl+Shift+R still work as before.
- **Freehand Brush**: paint directly over selected pixels as before, or draw a closed shape. When a paint stroke ends, all truly enclosed interiors fill automatically, including multiple independent circles or other irregular closed shapes. You do not need to paint each interior manually. Open strokes stay brush-width only; a real gap is not artificially closed. The selection preview shows exactly the effective mask after release.
- Unselected space is black by default, including the gap between separate circles. The complete inside of each painted closed shape retains the original desktop. No alpha channel is required for this result: standard H.264 MP4 and Intel QSV remain unchanged. Existing optional custom background and VP9 alpha WebM options remain available, but neither is required for the correction.
- Right-drag temporarily erases; use Paint / Erase buttons or B / E for persistent tool choice. Undo (Ctrl+Z), Clear (C), Tab to hide/show the toolbar. Intentional erasures remain excluded during later automatic fills until explicitly repainted or cleared; erasing an entire selection resets its exclusions. Outline + auto-fill is one Undo transaction. History remains bounded to 32 steps/32 MiB snapshot payload. Wheel or −/+ changes brush size. Esc cancels.
- Press **Record** or **Enter** after painting to capture; Ctrl+Shift+Enter requests capture and clipboard copy. Mouse release never starts either selection mode. A minimum 32×32 bounding region is required.
- The same binary mask is cropped to its tight half-open physical-pixel bounds and sent to the existing CPU/GPU mask pipeline. The outline in the selector is preview-only. Closed shapes are filled only after a completed paint stroke; the algorithm flood-fills exterior background with iterative scanline runs, using temporary RAM bounded by the selected bounding area plus its frontier. No raw video or selection temporary disk file is created by this fill. The eraser state uses a compact bitset and is included in undo snapshots.
- The selector hides and flushes the compositor on confirmation, then snapshots the first frame. QPC timestamps anchor the fixed recording duration. No FFmpeg test captures the real screen before confirmation.
- When a completed brush stroke forms valid bounds, a best-effort background synthetic encoder check may preflight its exact output configuration. At most one speculative probe is active; the final recorder reuses a successful matching command or performs its existing confirmed-size probe and fallback. No speculative capture or encoder compatibility bypass.
- A high-resolution waitable timer (supported Windows versions) supplements QPC; older systems use a standard timer/sleep fallback. When the bounded queue is full, expensive GPU crop/readback or GDI acquisition is skipped, rather than acquiring frames that cannot be queued. One consumed buffer is recycled to avoid repeated full-frame allocation. Duplicate CFR slots preserve timing; real performance gaps are distinguished from idle DXGI frames. Quiet audio and excessive performance gaps appear in the status and log, not a blocking warning dialog. A real recording or export failure still receives its existing error/warning behavior.

### New live pipeline and fallback policy
| Route | When used |
|---|---|
| D3D11 DXGI capture -> GPU brush/rectangle mask -> NV12 D3D11 video processor -> native MF H.264 surface submission | **Candidate**, Auto/Intel + Original bitrate mode + supported Intel output. Requires a registered hardware H.264 transform, actual matching hardware transform identity, D3D11 awareness and a tracked-sample queue. If startup verification fails, automatically use pipe fallback. The first instant GDI snapshot is uploaded once. |
| D3D11 DXGI -> GPU selection/cursor mask -> bounded readback -> FFmpeg h264_qsv -> MP4 | Auto/Intel with Intel DXGI available. Preserves quality presets/CRF and lets the validated FFmpeg oneVPL encoder receive NV12 via the streaming input. GPU masking is not an end-to-end zero-copy claim. |
| Exact physical-pixel GDI capture -> CPU selection mask -> streaming FFmpeg h264_qsv (or available chosen encoder) | GPU capture unsupported, display spans outputs, or GPU acquisition failure. |
| Exact masked frames -> streaming libx264 -> MP4 | Hardware synthetic or actual-size preflight fails, explicit CPU or 4:4:4 source quality selected. |

The verified v1.1.0 GPU diagnostic on the user's Intel Iris Xe / driver 31.0.101.4255 / FFmpeg 7.1.1 reported strict `ddagrab,hwmap=derive_device=qsv:mode=read+write+direct,format=qsv` H.264 output (150/150 frames at 30 FPS, 300/300 at 60 FPS, and 150/150 at 800×600). It also reported that scale_qsv/vpp_qsv RGB->NV12 and direct HEVC failed. This is evidence for interoperability, **not proof that the custom shader, Media Foundation writer or exact MP4 path runs on that driver**. A standalone static FFmpeg CLI cannot accept this app's arbitrary D3D11 texture handles, so native MF is a separately gated surface-input candidate and FFmpeg QSV uses a bounded CPU readback when needed. Native MF intentionally does not substitute a fixed bitrate for the selected High/Balanced/Ultra CRF settings. A fully GPU-resident result requires successful Windows acceptance; strict mapping alone does not prove absence of driver-internal copies. DXGI cursor shapes (color, monochrome and masked-color) are handled by the GPU shader before applying the selection mask; if separate visible pointer metadata is unavailable the pipeline falls back. A pointer already composited into the desktop by a driver cannot be removed by DXGI.

### Storage and resource use
- **Zero raw video disk spool.** No live `.frames.bgra`, and no duration-proportional BGRA temporary storage. A 96 MiB target queue cap (1–12 frames; if an individual frame exceeds 96 MiB it gets one slot, hard validation at 256 MiB/frame) is independent of duration. At 1920×1200, 10 frames = 92,160,000 bytes (~87.9 MiB); the producer, previous frame, one recycled buffer, brush bitmap/history during editing, D3D11 textures, encoder and OS have additional memory usage. Native MF uses tracked samples and up to 12 submitted surface slots; default sink throttling retained. GPU copies and explicit readback are logged, not mislabeled zero-copy.
- No-audio captures write the MP4 as recording proceeds. Audio modes write an already-compressed video-only MP4 and short PCM WAV tracks, then mux AAC without reencoding the source video. Enhancement modes may create additional compressed outputs. Transparent WebM uses the compressed MP4 plus a single grayscale mask file, then deletes the mask; small alpha-edge quality differences from lossy MP4 are possible. Final size depends on selected quality/bitrate, motion, duration and audio. An 8 Mbit/s, 10-second video is about 10 MB before overhead.
- Logs: first-frame delay, selected physical coordinates, encoder checks, route, queued/rejected and repeated frames (idle, backpressure skips, missed scheduler and deadline slots), raw spool bytes=0, capture process CPU and peak working set, FFmpeg PID CPU/memory, and optional PDH GPU Engine per-process samples. GPU counter names/availability vary by driver; absent data is not treated as 0. A requested audio failure retains the compressed video-only recovery where available. Cancel discards incomplete outputs.
- Runtime fallback can change acquisition while keeping the masked pixels (D3D11 -> GDI) or select a different encoder during startup probes. If a committed live encoder or GPU device fails midstream the app reports the failure rather than inventing replacement footage or pretending the recording can be reconstructed without a raw spool. Test on Windows to verify exact latency, native MF eligibility and actual resource usage.

### Test scope
Portable C++ and actual FFmpeg CPU synthetic pipe/mask tests passed on Linux. Actual C++ brush mask-to-MP4/WebM integration also passed, including the two-circle corrective test through ordinary and enhanced H.264 MP4. Win32 adapter source wiring checked; default rectangle create/move/resize/explicit confirmation tested in the portable coordinator. The Windows build, overlay appearance/interaction, DXGI/HLSL, hardware MFT, Intel QSV live path, PDH, WASAPI and actual latency require Windows acceptance; no Windows executable is prebuilt or claimed tested.

---

## Historical release notes (not current v1.4.0 operating instructions)

## v1.3.6 — Instant Region & Freehand Capture

### Install / update
1. Extract this ZIP into a NEW directory; retain v1.3.5 as backup.
2. If the old app used a local `tools` directory, copy ONLY its existing FFmpeg/FFprobe binaries and matching DLLs into the new tools directory. Existing MSYS2 UCRT64, FFmpeg on PATH and per-user settings continue to work.
3. Double-click `Build_and_Run.cmd` (or `build.bat`, then `run.bat`). The source package deliberately includes no stale EXE.
4. Optional: run `test.bat` for nine C++ regression suites. With Python, FFmpeg and FFprobe available on PATH, run `python tests/native_region_ffmpeg_integration.py` for the synthetic real-encoder test.

### Use
- **Rectangle**: drag the exact area, release the mouse to start recording. Hold **Shift while releasing** for the existing adjustable handles/action toolbar (Capture, Capture + Copy, Select Only and Cancel). Holding Shift while opening Rectangle also retains the old adjustable workflow and optional restore-last setting.
- **Freehand**: hold the mouse button and draw a perimeter. On release the path automatically closes; only the interior is retained (even-odd rule for concave or crossing paths). ESC cancels. Very small, empty, or degenerate paths do not create a valid recording.
- **...** beside Freehand: optional transparent WebM (in addition to standard MP4), custom solid MP4 background or reset to black. Black is the default. Transparent WebM uses VP9 with alpha and optional Opus audio; compatible FFmpeg/libvpx/libopus builds and players are required. Selecting a custom color disables the transparent option. The MP4 remains the clipboard/export target.
- Geometry and output resolution are distinct. Native capture uses physical screen pixel edges, including negative monitor coordinates. Only the chosen half-open rectangle is acquired. Freehand captures its bounding rectangle in memory, immediately masks exterior pixels before temporary storage/encoding, and clips the cursor/annotations to the mask. For odd dimensions, the encoded native canvas pads the right/bottom by at most one pixel (solid background, alpha 0), never expands screen acquisition. Existing resolution, quality and enhancement controls can intentionally resize or crop the already-masked video.
- The previous rectangle may still be selected through the source dropdown; freehand boundaries are not silently saved as reusable unmasked rectangles. Redraw a freehand path for each recording.

### Recording implementation and practical limits
- Process manifest requests Per-Monitor V2 DPI awareness; selector input is mapped using ClientToScreen. A native Windows desktop DC is prepared before selection; the first frame is acquired after hiding the overlay and flushing the compositor. No FFmpeg version/device/encoder preflight or one-second trial occurs before custom-region acquisition. Logs measure confirmation-to-first-frame latency. Exact display timing depends on compositor/CPU/GPU load and is not guaranteed.
- The first frame is buffered and subsequent frames are sampled on a QPC timeline. The custom region uses a temporary masked BGRA spool, then FFmpeg encodes the captured frames using existing GPU candidates and CPU fallback. This intentionally decouples capture from encoder startup and allows fallback without recording a different moment. Entire desktop/monitor/window flows retain the existing v1.3.5 FFmpeg workflow.
- Raw spool disk requirement = evenWidth × evenHeight × 4 × FPS × duration seconds, plus output space. Example: 1920×1080 at 30 FPS for 10 seconds requires roughly 2.49 GB decimal temporary space. A fast local SSD is recommended. Use a smaller selection or lower FPS/duration if disk bandwidth or space is limited. Changing final enhancement size alone does not change native spool dimensions. The app checks remaining disk space and deletes temporary frames on normal completion, cancellation or handled failure. A crash/power outage can leave a .frames.bgra file; delete it after the app exits if no recovery is needed.
- Slow frame slots are repeated to preserve the fixed recording timeline and logged. A warning appears if more than 10% are repeated. There is no artificial pre-selection recording. WASAPI audio initializes independently from video and aligns packets to the first-frame QPC origin; unavoidable missing initial audio is filled with silence. DirectShow uses approximate process-launch offset (actual hardware latency may differ).
- Transparent WebM is an optional original-resolution/legacy-resolution companion, produced from the masked raw frames before enhancement. Failure to create the companion does not discard the verified MP4. H.264 subsampling and enhancement filters can soften the mask boundary but cannot recover the removed exterior desktop information.
- Windows display changes cancel active native capture instead of silently shifting the region. Protected content/secure desktop may appear black or fail capture.

### Validation scope
Nine portable regression suites and actual synthetic H.264/VP9 output integration were run. The host is Linux, not Windows. UCRT64 compilation, live mixed-DPI monitor behavior, first-frame timing, overlay cleanup, WASAPI/DirectShow sync, and hardware encoder availability still require the Windows acceptance test in TEST_REPORT.md.

## v1.3.5 — FFmpeg Capture Command Recovery & Custom Resolution

The reported FFmpeg build rejected `-thread_queue_size` as an input option even
though the previous command placed it before `-i desktop`. This release removes
the option from both gdigrab and DirectShow input groups, letting FFmpeg choose
its default queues. No replacement output/muxer queue option is forced. Older
FFmpeg builds may have different buffering behavior; verify live A/V capture.

- Logs local FFmpeg version, advertised devices/encoders, full Windows command,
  exit codes and elapsed time separately from FFprobe/progress data.
- Checks the actual desktop/audio input with a one-second null-output probe.
  If the optional probe size/duration flags are rejected, retries once without
  them. If input still fails, aborts rather than cycling encoders.
- Tests actual one-second desktop encodes to a temporary MP4 for each available
  candidate, verifies its metadata with FFprobe when available, and then starts
  the full recording. For native WASAPI, only video is preflighted; recording
  still initializes and verifies the requested audio endpoints as before.
  Temporary preflight MP4 is removed; setup takes additional time.
- Encoder failures may advance to the existing CPU fallback; source-option errors
  terminate with a diagnostic. NVIDIA runtime detection remains in effect.
- Select a non-Original quality preset, then **Output resolution > Custom dimensions**.
  Enter even width and height between 32 and 4096 pixels. Choose:
  - Fit: maximum proportional size within the bounds, may be smaller than the canvas.
  - Fill: crop the centered source and scale to exact width/height.
  - Stretch: exact width/height, may distort the aspect ratio.
  - Pad: proportional fit centered on a black canvas of exact width/height.
  All use Lanczos scaling and square-pixel output. Rounding to even pixels may
  slightly alter aspect ratio (especially very small or extreme aspect ratios).
  Existing native/preset outputs are unchanged. Custom settings persist.
- Output dimensions control encoded pixels, not the CSS display size of video
  pasted into a different site. The receiving application may resize it.
- No AI and no new runtime dependencies. Existing FFmpeg/FFprobe and MSYS2 tools
  are used. Extract separately, copy local tools/DLLs only if necessary,
  double-click Build_and_Run.cmd, then run test.bat (eight suites).

## v1.3.4 — Win32 Compiler Compatibility & Build Stabilization

Corrective release based directly on v1.3.3. Fixes the Windows legacy `near` macro
collision in quality validation, the potential `small` font identifier collision,
and misleading indentation in two independent WASAPI file checks. No change to
encoding, quality options, capture, audio or dependency requirements. The added
`win32_macro_test.cpp` runs the quality suite with actual Windows headers on Windows,
and with simulated legacy macros on Linux. Run `test.bat` for all seven suites.

Extract into a separate folder or use a backed-up copy, preserve existing tools and
matching DLLs, then double-click `Build_and_Run.cmd`. Do not copy older executables.

## v1.3.3 — Video quality engine

**Install/update without changing offline dependencies:** Extract this complete source ZIP into a
new folder; leave your stable v1.3.2 folder untouched. Keep your existing MSYS2 UCRT64 compiler,
FFmpeg, FFprobe and any matching shared DLLs. If your FFmpeg binaries were stored in the old
application's local `tools` folder, copy that folder's binaries/DLLs (not old source or old
`dist` executables) to the new `tools` folder. If FFmpeg is on PATH or in the existing
MSYS2 installation, no copy is necessary. Double-click **Build_and_Run.cmd** (or `build.bat`,
then `run.bat`). No installer or internet connection is required if dependencies are present.
This source delivery intentionally does not include the old v1.3.2 executable: the new
Windows EXE must be compiled on your computer. The build uses temporary output before
publishing the executable; `run.bat` checks the version marker.

Choose **Video quality: High** in the main window to open the new dedicated settings
dialog. Click **Apply** to save, or **Cancel** to leave existing settings unchanged.
The existing per-user settings file is backward-compatible; all old fields continue
to be read and saved. New quality fields are optional with the following defaults:

| Setting | Default |
| --- | --- |
| Preset | High quality |
| Source resolution | Native selected desktop/region pixels (even dimensions) |
| Final codec | H.264 |
| Final size | Native (optional fit to 1080p, 1440p, 2160p; preserves aspect ratio within canvas) |
| Source / final CPU CRF | 14 / 17 |
| Sharpen | Light |
| Color correction / denoise | Off |
| 4:4:4 chroma | Off (4:2:0 for compatibility) |
| Retain original recording | On |
| Audio | Existing WASAPI / DShow choice; AAC 192 kbps in quality modes |
| FPS | Existing 15/24/30/60 selection, unchanged |

- **Original / Instant:** retains the v1.3.2 fixed-bitrate, resolution-cap H.264 path with no enhancement.
- **Balanced:** native source quality 16; final CPU CRF 21.
- **High:** native source quality 14; final CPU CRF 17.
- **Ultra:** native source quality 12; final CPU CRF 14.
  QSV, NVENC and AMF use their own quality-based controls, not identical CRF scales. AV1 CRF
  is adjusted for libaom's scale. These are quality targets, not file-size guarantees.
- Existing main-window resolution and bitrate are disabled in quality modes; use the
  quality settings for final size. The main-window FPS, encoder, duration, audio,
  cursor and annotation controls still apply. Source is always H.264; selected final
  codec is applied after verified source acquisition.
- Sharpen: Off, Light, Moderate, Adaptive (light sharpening only on upscale).
  Optional mild color correction and light denoise are deliberately off initially;
  they may change UI colors or remove fine text. No AI, no frame synthesis, no cloud.
- Optional **4:4:4** uses CPU encoders for source and output; reduces compatibility
  with some Windows players, browsers and upload destinations. H.264 / 4:2:0 is
  recommended for HTML/Base64. HEVC and AV1 also depend on destination support.
- FFprobe is required in quality mode (and for audio in original mode). Missing
  FFprobe is reported before capture; choose Original only if the original requirements permit.
- The encoder preference determines available candidate order. Real probes include a
  short actual MP4 encode and selected filters. Unavailable hardware is skipped or
  falls back to the same-codec CPU encoder (libx264, libx265, libaom-av1). Some FFmpeg
  builds lack these optional codecs. If all enhancement attempts fail, the
  validated source H.264 MP4 remains the output; the log describes the fallback.
- Post-processing runs on the existing worker thread. The main window displays FFmpeg
  progress during encoding and validation afterwards. Timeouts are bounded, and
  Ctrl+Shift+R or Cancel stops the current FFmpeg process. Canceling enhancement keeps
  the verified source; canceling an incomplete recording follows the old capture behavior.
- The final enhanced sibling file has suffix `.enhanced.mp4`. Source video is not
  overwritten. A temporary encode must pass FFprobe metadata checks (codec, size,
  pixel format, duration, frames, audio and FPS) and a full FFmpeg decode before
  publishing. If Keep original is off, removal occurs only after a successful
  validated publish. Audio is stream-copied from the captured source, not re-encoded.
- Copy output, one-shot Capture + Copy, playback and sidecars use the final verified
  path, or the valid original if enhancement failed. Canceled enhancement suppresses
  automatic copy and sidecars. The existing 64 MiB source limit for Base64 remains:
  text modes report an error, Hybrid can copy only the MP4 file if too large.
- Higher quality can require substantially more disk space, processing time, CPU/GPU
  and power. Quality-based output size varies with content. Native detail lost in a prior
  source cannot be recovered by upscaling. Use Balanced or Original on slower hardware.

**First launch verification:** Close the older app and back up
`%LOCALAPPDATA%\GeoInstantScreenCapture\settings.ini` before switching versions.
Run `test.bat`; record the 10-second test-pattern example in Original and High,
then compare resolution, frame rate, text clarity and size. Test Capture, Capture + Copy,
Select Only, Cancel, audio modes, enhancement cancellation and source preservation.
See TEST_REPORT.md for actual test evidence and remaining Windows checks.

## v1.3.0 — Advanced Interactive Region Selector & Precision Capture

Click **Select region** to open the persistent, per-pixel alpha selection overlay. Dragging in any direction (including bottom-right to top-left) creates a clear, undimmed selection surrounded by a translucent black desktop mask. Releasing the mouse keeps the selection active so you can adjust it repeatedly before confirming.

### Interactive selector controls

| Action | Mouse / Control | Keyboard |
| --- | --- | --- |
| Create selection | Click and drag in any direction | — |
| Resize (8 handles) | Drag any corner or edge cyan handle | Alt+Arrow (1 px), Alt+Shift+Arrow (10 px) |
| Move selection | Drag anywhere inside the selection | Arrow (1 px), Shift+Arrow (10 px) |
| Capture (MP4) | Click **Capture** (blue) | Ctrl+Enter |
| Capture + Copy | Click **Capture + Copy** (green) | Ctrl+Shift+Enter |
| Select Only | Click **Select Only** (slate) | Enter |
| Cancel | Click **Cancel** (dark gray) | Esc |

The live dimension pill shows physical source pixels (e.g. `1280 × 720 px`) and optionally coordinates when `selector_show_coordinates=1` is set in `%LOCALAPPDATA%\GeoInstantScreenCapture\settings.ini`. If resolution scaling is enabled or source dimensions are odd, the status bar notes that the encoded MP4 output will be scaled/rounded to even dimensions.

Selector preferences (`selector_border_color`, `selector_border_width`, `selector_handle_size`, `selector_overlay_opacity`, `selector_show_dimensions`, `selector_show_coordinates`, `selector_restore_last`, `selector_show_toolbar`) persist in the same `settings.ini` (`schema=1`) and remain fully backward compatible with v1.2.0 settings.

## v1.2.0 — Screen Annotation & Cursor Studio

Enable **Annotation tools** in the main Capture Source section, then start a recording. By default the cursor halo and annotation toolbar are enabled. The floating toolbar is shown while the actual screen recording is underway (including when the main window is minimized). It starts in **Mouse mode**, so normal website interaction still works.

### Annotation tools

| Tool | Action |
| --- | --- |
| Mouse | Click through to the application; existing marks stay visible |
| Pen | Draw freehand by dragging |
| Arrow | Drag from the tail to the arrowhead |
| Box | Drag between two corners |
| Ellipse | Drag between two corners of the ellipse's bounding box |
| Marker | Draw a translucent highlighter stroke |
| Undo | Remove the last stroke or shape |
| Clear | Remove all drawn marks |
| Cursor halo | Follow the mouse with a visible colored ring |
| Click rings | Animated rings on detected mouse-button presses |
| Color / Width / Halo | Choose stroke color, thickness and halo radius |
| Hide | Hide the floating toolbar |

Select a drawing tool, then drag on the recorded area. Right-click on the annotation canvas or select Mouse to return to normal clicks. The overlay remains transparent/click-through in Mouse mode. Press Undo or Clear whenever needed. Drawings exist only for the current capture attempt; annotation options are persisted in the same settings.ini as your recording preferences.

### Recording-only keyboard shortcuts

| Shortcut | Action |
| --- | --- |
| Ctrl+Shift+1 | Pen |
| Ctrl+Shift+2 | Arrow |
| Ctrl+Shift+3 | Box |
| Ctrl+Shift+4 | Ellipse |
| Ctrl+Shift+5 | Marker |
| Ctrl+Shift+D | Toggle drawing mode |
| Ctrl+Shift+M | Return to Mouse mode |
| Ctrl+Shift+H | Toggle cursor highlight |
| Ctrl+Shift+Z | Undo |
| Ctrl+Shift+X | Clear |
| Ctrl+Shift+T | Show / hide floating toolbar |
| Ctrl+Shift+R | Existing recording start / cancel |

The toolbar remains available if the hide/show shortcut cannot register. If other shortcut registration conflicts occur, click the corresponding toolbar controls. These annotation shortcuts are registered only during recording and released when it ends. The click effects are detected with a lightweight button-state poll; extremely short taps between polls may be missed.

The annotations use native topmost layered Windows desktop overlays with a premultiplied BGRA raster, within the selected screen rectangle. The existing FFmpeg gdigrab capture remains unchanged and is intended to include the visible overlays. Actual inclusion/appearance depends on the Windows desktop compositor, screen-capture engine and target hardware; verify on the target Windows machine. There is no separate editable annotation track in the MP4. The toolbar may also appear in the recording if it overlaps the selected region: move it outside your selected region when possible, or hide it using Ctrl+Shift+T. For very large capture regions (over 28 million pixels or 32767 px per dimension), annotation tools are disabled with a warning; normal recording continues.

The overlays shut down on recording completion, cancellation or retry. The earlier MP4, audio, Base64, clipboard, external encoder and persistent-output-folder functionality is unchanged.

## v1.1.1 — Persistent Settings Edition

Every user-configurable field is restored across app launches. Settings live in Windows Local AppData, not the EXE or extracted ZIP folder, so building a newer version in a different directory does not reset them.

- Output folder (including Unicode characters, spaces, percent signs and equals signs).
- Capture source, selected monitor/window and custom-region coordinates.
- Recording duration, frame rate, resolution cap, bitrate and encoder.
- Audio mode and the last DirectShow device; rescanning DirectShow preserves the selected or manually entered device.
- Clipboard mode, auto-copy, sidecar export, minimize-on-record and cursor visibility.

Changes to dropdowns, checkboxes and Browse are saved immediately. Text edits are saved after 250 ms of inactivity or on loss of focus; settings also flush on recording start, normal close, and Windows session shutdown. The bottom-right settings status reports success or a failure. The file is written to a same-folder temporary file and replaced only after the complete payload is written and flushed, protecting the previous file from an incomplete write.

The configuration path is `%LOCALAPPDATA%\GeoInstantScreenCapture\settings.ini`. Format help displays the resolved path and any save/load error. The settings file contains preferences only, not MP4 files or credentials.

Set the desired settings **once** in v1.1.1. Earlier releases did not persist them, so this release cannot recover settings lost by an earlier app exit. A saved output folder is restored even if a removable drive is temporarily disconnected. Invalid or blank duration/bitrate edits do not overwrite the last valid value. If a saved monitor/window/custom region is no longer available or the saved window title matches multiple windows, select a source manually or use Refresh; the app will not quietly switch to the full desktop.

To reset: close the app and rename settings.ini (e.g. settings.backup.ini). The app will create a fresh default configuration on its next launch. Avoid running two instances while changing settings: the most recently saved values are the ones restored.

## v1.1.0 — Audio Studio & modern UI

- Native Windows WASAPI loopback for system output and default microphone capture.
- Default System audio mode, optional Microphone, Both, DirectShow and No audio.
- Streamed temporary audio files are aligned to the recording launch clock and mixed into the original H.264 MP4 as stereo AAC (128 kbps) without re-encoding video.
- FFprobe verifies the video and required AAC audio stream/durations. FFmpeg volume analysis warns when selected sources or the output are silent or very quiet.
- Modern light card-based GUI with navy header, blue recording control and custom original monitor/play/waveform icon (ICO, seven sizes, PNG); the Windows EXE embeds the icon, manifest and version resources.
- Retains all prior capture, encoder fallback, global hotkey, Base64, original MP4 and clipboard options, including the v1.0.1 Windows macro fix.

## Quick start for Geo

1. Extract the entire ZIP to a normal Windows folder (do not run inside an archive viewer).
2. Install FFmpeg if it is not already installed. Run **install_ffmpeg.bat** and follow the prompts, or place Windows x64 **ffmpeg.exe** and **ffprobe.exe** in **tools/**. FFmpeg's libx264 encoder should be available. Both ffmpeg.exe and ffprobe.exe are required for audio recording. The app checks its own folder, the tools folder, PATH and common MSYS2 locations. Restart the application after changing PATH.
3. Run **build.bat**. It automatically looks for the GCC compiler at `D:\msys64\ucrt64\bin\g++.exe`, `C:\msys64\ucrt64\bin\g++.exe`, then PATH.
4. Run **run.bat** or open **dist\GeoInstantScreenCapture.exe**. run.bat builds if no matching v1.3.5 executable/version marker exists.
5. Choose a recording source, duration, resolution and output mode; press **START RECORDING**. Default: 10 seconds, 30 FPS, High quality native source, **system audio via WASAPI**, HTML output, auto-copy enabled. Original mode retains the default 720p cap and 1000 kbps legacy settings.
6. Once recording finishes, paste into a compatible application using Ctrl+V. The original MP4 is saved regardless of clipboard operation. Use **Play MP4** to open the original, **HTML preview** to open a standalone playable Base64 embed in your default browser, and **Copy output** to copy again with a different mode.

The archive is a complete **buildable source package**, not a precompiled or signed Windows installer. FFmpeg is a third-party dependency installed separately. This package has not been compiled or executed on Windows in the preparation environment.

## Compiler setup (if necessary)

Install MSYS2 from https://www.msys2.org/ and open its **UCRT64** terminal. Install the compiler using:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-binutils
```

Then double-click build.bat. The build uses windres.exe to embed the icon and manifest, and links the GCC runtime libraries statically. Keep the tools folder accessible relative to the executable or install FFmpeg on PATH.

## Capture settings

- Entire desktop (including multiple displays), one monitor, visible window rectangle, or drag-to-select a custom screen region. Refresh sources after opening/closing apps or changing monitor arrangement.
- Capture uses FFmpeg's Windows gdigrab input, not DXGI or Windows Graphics Capture. Selected windows must be visible; it records the rectangle as it appears on the desktop. Moving or covering the selected window will affect the captured content.
- Duration: 10–300 seconds. A completed recording is intended to last the selected duration. Cancel discards the incomplete capture.
- Output: native resolution or capped at 480p, 720p or 1080p, preserving aspect ratio and using even dimensions in Original mode; quality modes also offer optional Lanczos upscale.
- 15/24/30/60 FPS, configurable 200–15000 kbps video bitrate in Original mode; actual quality and file size depend on device, encoder and motion.
- Auto encoder probes NVIDIA NVENC, Intel QSV and AMD AMF, then falls back to libx264. A preferred hardware encoder also falls back to CPU. Capture failure can trigger a fresh attempt with the next candidate.
- Five audio modes: System audio (native WASAPI loopback, default), Microphone (native WASAPI), System audio + microphone (two-source mix), DirectShow device, and No audio.
- Include/exclude pointer. Optional minimization while recording; restore via taskbar if needed.
- Ctrl+Shift+R global hotkey starts or cancels capture if available. Start/Cancel buttons remain available.
- Logs for the last attempt can be opened in the app. MP4 is finalized with H.264, YUV420P and faststart (moov atom placed near beginning). FFprobe verifies H.264, duration, and required AAC stream for audio captures. In No audio mode, FFmpeg decoding is available if FFprobe is missing. FFmpeg may be unable to capture protected content.

## Audio recording

1. Select **System audio (WASAPI)** to capture sound playing through the Windows default playback device, including browser/video/app audio. Stereo Mix is not needed.
2. Select **Microphone (WASAPI)** to capture the default Windows microphone.
3. Select **System audio + microphone** to capture both and mix them into one stereo AAC track; verify that both default endpoints are working.
4. Select **DirectShow device** and press **Scan DirectShow** to discover a legacy audio source. Choose a discovered device or enter its exact name.
5. Select **No audio** only when you explicitly want a silent clip.

The native recorder opens the default endpoints in shared mode and writes temporary local WAV streams while FFmpeg records video. Audio packets carry Windows performance-counter timestamps; gaps are padded and overlaps trimmed. The mux aligns audio using the FFmpeg launch timestamp, converts source formats to stereo 48 kHz, and writes AAC 128 kbps. Actual A/V alignment is approximate because desktop capture begins after the FFmpeg process is launched. Device switches, slow FFmpeg initialization and driver timing can affect synchronization; exact sample-level video/audio synchronization has not been verified on Windows.

Default Windows endpoints are used (not per-app audio or arbitrary WASAPI device selection). A silent or very quiet signal is flagged after recording; the app cannot create sound that was not played or captured. An unavailable endpoint is reported as an error instead of silently switching off requested audio. For native audio a disk-backed WAV is temporarily needed; it is deleted when capture completes, fails or is canceled normally. Abnormal termination can leave temporary files.

The original MP4 and all its Base64/HTML/JavaScript exports include the AAC track once audio verification succeeds. Browser players may require a user click to play sound; a target application can still reject the embedded data.

## Clipboard output modes

| Mode | Clipboard contents | Usage |
|---|---|---|
| Raw Base64 | Unicode text | Decode on your own system |
| Data URL | Unicode text | `data:video/mp4;base64,...` in a compatible HTML environment |
| HTML video embed | HTML source as text and Windows HTML Format | An HTML source editor or compatible rich-text target |
| JavaScript | Unicode text | Insert into web code you control |
| Actual MP4 file | Windows CF_HDROP | Explorer or compatible file-attachment application |
| Hybrid | HTML source, HTML Format, file drop | Receiver chooses which supported format to consume |

**Universal video rendering is not possible.** Chat, email, rich-text editors and hosted websites may reject data URLs, strip video markup, or limit clipboard payloads. Paste the actual MP4 file or use an authorized upload method in such cases. Clipboard copy does not automatically paste or upload anything.

Example HTML pattern (the app will substitute a real string):

```html
<video controls playsinline src="data:video/mp4;base64,BASE64_DATA_HERE"></video>
```

For successful automatic display without hosting, use **HTML preview** or paste the generated embed into a local HTML document, then open it in a compatible browser.

## Export files

Default output directory: Windows Videos / GeoInstantScreenCapture. You can change the destination.

Every successful recording produces a timestamped MP4 and diagnostic log. Enable **Save all Base64 exports** to additionally create:

- .base64.txt — raw Base64
- .data-url.txt — video data URL
- .embed.html.txt — HTML video snippet
- .embed.js — standalone JavaScript snippet
- .html — a complete self-contained HTML video preview

The HTML preview button creates the .html file even when the all-exports checkbox is off. Base64 increases binary size by roughly one-third. To avoid very high memory use, Base64 output is limited to MP4 files of at most 64 MiB; larger recordings can still be saved and copied in MP4 file mode. Multiple exports can consume approximately six times the original MP4 size in additional storage. With a 10s clip at 1000 kbps, the estimate is 1.25 MB for MP4 video payload and 1.67 MB for Base64, excluding container/audio overhead. Clipboard text also uses UTF-16 on Windows.

## Privacy

The app runs only on explicit user action. It does not upload files, send analytics, capture continuously, persist in the background, or register for Windows startup. The user must be authorized to capture the displayed content. Avoid recording sensitive data and clear the clipboard after copying private content. Choose **No audio** if you do not need sound. System audio is enabled by default; microphone recording requires explicit Microphone or Both selection.

## Troubleshooting

- FFmpeg missing: use install_ffmpeg.bat, tools folder, or add FFmpeg to PATH.
- Failure with GPU: CPU fallback is automatic. Choose CPU explicitly if needed.
- Capture failed: open **Diagnostic log**. Check input coordinates, audio device permissions, FFmpeg build, disk space.
- Silent recording: confirm sound is currently playing through the default Windows playback endpoint. For microphone, select Microphone or Both and allow access in Windows Privacy & security > Microphone. If using DirectShow, select a valid device. Sound below approximately -60 dBFS raises a warning; an audio track may exist even when playback is silent.
- Audio capture failure: read the diagnostic log. When the native video recording succeeded but audio finalization failed, a clearly named .video-only.mp4 recovery may be retained; it is not treated as a successful audio recording or copied automatically.
- Clipboard blocked: wait and click Copy output again, or choose MP4 file mode.
- Paste shows code: the target does not interpret HTML. Open HTML preview or use an MP4 attachment.
- Video too large: choose Balanced, a smaller source region, lower FPS or duration, or select MP4 file mode. In Original mode reduce bitrate or resolution.
- Global shortcut unavailable: another app owns it; use the button.
- Black screen: protected or elevated content, secure desktop, driver issues, or source no longer visible. Run only with required permissions; do not attempt to circumvent content protection.

## Testing

Run test.bat after installing the compiler. It also verifies persistent preferences, Unicode paths, atomic file replacement, preservation after rejected invalid writes, and the annotation raster/geometry/alpha rendering. It verifies Base64, clipboard offsets, quoting, resolution, capture arguments, timestamped WAV writing, gap/overlap handling and audio mux argument construction. See TEST_REPORT.md for the preparation-time checks and limitations.

License: source provided for Geo's use and modification. FFmpeg and its encoders are independently licensed and are not included.

For a ready-made playback demonstration before building, open
**examples/10_second_test_pattern.html**. It has a genuine 10-second MP4
encoded into its HTML source as Base64, from a synthetic FFmpeg test pattern.

Open **examples/10_second_audio_demo.html** to test a self-contained Base64 video with a synthetic mixed two-tone AAC audio track (press Play, then unmute if your browser requires it). This is a generated test fixture, not captured microphone or system sound.
