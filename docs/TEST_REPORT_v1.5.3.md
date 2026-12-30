# v1.5.3 validation report — December 29, 2026

## Result
Source update prepared from the exact v1.5.2 ZIP in the user's Library. The input ZIP passed integrity verification. No original project file was deleted. This is a **source release candidate**, not a verified Windows executable.

### Executed in the Linux preparation environment
- 15 native C++20 regression executables: core, audio, preferences, annotation, region selector, quality, capture compatibility, freehand, stream queue, brush, interior fill, face timeline, face continuity (including new combined modes), tracking, and simulated legacy Win32 macro compatibility.
- Five real FFmpeg integration scripts: continuity, compact face timeline, native region, quality enhancement, direct streaming/brush/alpha. All passed with generated synthetic frames/audio; no live Windows capture.
- Three static wiring scripts: selector, audio continuity, and new tracking controls/ABI/settings/worker routes. Passed.
- One mocked UCRT64 build recovery suite: seven OpenCV package selection and failure/preservation cases. The compiler, model verification and Windows runtime were mocked.
- One supplementary Linux OpenCV 4.10 C runtime oracle: synthetic multi-scale appearance movement, disappearance and global reacquisition, matching the Windows smoke fixture. Passed. The oracle mirrors the algorithm; it does not compile or execute the C++ DLL.
- Shell syntax check, control ID uniqueness (25 tracking controls), version metadata check, input/output ZIP integrity and payload SHA-256 manifest verification.

**25 executed test suites, zero failed.** See docs/VALIDATION_v1.5.3.log for the actual portable regression output, including the supplemental oracle. Source-level wiring and mock checks do not constitute native Windows/OpenCV compilation.

### Not executed / outstanding acceptance
- UCRT64 GCC/Win32 application/resource compile, OpenCV 5.x (or 4.x) DLL compile/link, native Windows smoke executable, YuNet/SFace actual face detection/recognition and video tracking, real GPU/OpenCL/QSV hardware behavior, screen capture and DPI, WASAPI devices, actual UI rendering, and performance on the Intel Iris Xe computer.
- No face accuracy benchmark; confidence/similarity are configurable scores, not accuracy percentages.
- The Windows smoke test has been expanded to check new exported ABI, synthetic object movement, disappearance, two-target reacquisition and profile serialization/reload. It is included for the user's actual build, but was **not run in this environment**. Use Build_Face_Engine.cmd, Build_and_Run.cmd, test.bat and the Windows acceptance checklist in FACE_TRACKING.md.

### Decisions / limitations
Object tracking is a model-free hybrid of multi-scale appearance matching, motion prediction, original-reference comparison and scene/ambiguity safeguards, not YOLO semantic class detection. The fixed inference window and actual accuracy remain hardware/video-dependent. Optional OpenCL may fall back to CPU; the face inference remains CPU-based. Manual mode has a 30-minute safety cap. Pre-buffer has a 96 MiB memory cap and can deliberately retain preceding target-absent scenes; it is off by default. Profiles are opt-in, local and unencrypted. Smart crop is an optional output view; original recording rectangle remains the search region. Keeping an old release backup is recommended.
