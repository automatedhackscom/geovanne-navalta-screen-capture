# v1.5.4 validation report — December 29, 2026

## Result
Source release candidate prepared from the exact v1.5.3 ZIP in the user's ChatGPT Library. Original SHA-256:
`12cf67820e63d92fa154a5fc90e2bea385efb0f5d490595ab83642b7b2252e1e`.
The source ZIP passed integrity verification. No original project file was deleted. Existing non-face recording engines, quality, selectors, annotation, clipboard, and audio-slicing algorithms remain unchanged.

### Executed in Linux
**26 executed suites, 26 passed, zero failed.** See docs/VALIDATION_v1.5.4.log for actual output.
- 16 compiled and executed C++20 regression suites: core, audio, settings, annotation, selector, quality, compatibility, freehand, stream, brush, interior fill, face timeline, continuity, tracking, simulated Win32 macro compatibility, new async tracking.
- New focused tests: canonical settings readback, invalid serialization refusal without overwriting valid file, tamper detection, legacy preset restoration, new settings roundtrip and caps, CPU/Auto/OpenCL policy, observed 2157 ms spike fallback, resolution hysteresis, scene event debounce, face margin, CFR timestamp calculations, freshness limit, producer independent of consumer, bounded queue/drop-oldest and exact retained source slots, wakeup on finish.
- Five real FFmpeg integration suites: face/continuity audio and frame timing, native capture arguments, quality enhancement, streaming and masks. Inputs are synthetic; not GDI or WASAPI device recordings.
- Three source-level wiring suites verify original and new routes, not native compilation or UI.
- One mocked UCRT64 build recovery suite (seven package selection/error scenarios).
- One actual Linux OpenCV 4.10 C runtime oracle mirroring the existing synthetic appearance movement/loss/reacquisition algorithm; not a build or test of the Windows DLL.
- Post-audit rechecks: new focused regression, settings regression and both tracking/continuity wiring scripts passed again.
- Shell syntax, unique tracking control IDs and wiring, version metadata, ZIP CRC and all SHA-256 manifest entries checked.

### Not executed / outstanding Windows acceptance
- Native Windows UCRT64 GCC/Win32 EXE and resource compilation, OpenCV 4/5 DLL compilation/link/runtime loads, newly expanded native smoke executable, actual YuNet/SFace model inference and face accuracy.
- GDI capture under real monitor layouts/DPI, Win32 settings dialog layout & restart persistence, OpenCL driver and Intel Iris Xe latency/throughput, QSV encoder, real WASAPI devices/audio sync, stop/save during driver stalls, memory/CPU usage and long recordings.
- No actual measured speedup, loss rate, GPU usage, or face accuracy improvement is claimed on Windows. The CPU fallback policy was simulated using latency inputs; no real OpenCL backend or hardware benchmark ran here.
- Windows build scripts and test.bat are included. Rebuild both EXE and DLL; the new app requires three additional versioned exports. Original model/FFmpeg dependency installation and reuse workflows remain.
- See FACE_TRACKING.md for manual acceptance.

### Decisions / limitations
CPU is the default to avoid unexpected OpenCL initialization/stalls; Auto or requested OpenCL can be selected. OpenCL path is a template operation only, not guaranteed GPU execution and not SFace/YuNet GPU inference. A blocked in-flight driver call cannot be interrupted safely; capture continues independently, but frames that age out are discarded. The output is still compact in target-only modes; it intentionally omits unverified and absent samples and may be shorter than elapsed time. Continuous black/freeze and separate audio retain elapsed audio timing. Scene debounce limits duplicate events, not identity rechecks on suspected cuts. Default 15 FPS is maintained; 30/60 FPS are selectable targets, not guarantees. Pre-buffer remains opt-in and can include preceding absent frames. The new queue and pre-buffer each have separate bounded memory, with a one-frame minimum for large sources. Face rival margin is a heuristic, not a calibrated probability. Settings are applied only after readback; should the storage fail after replacement, the current UI does not apply unverified values, and the on-disk state must be checked. Keep the old release as backup.
