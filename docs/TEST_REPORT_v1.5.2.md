# v1.5.2 validation report — 2026-12-29
Baseline: saved v1.5.1 source tree verified against its package manifest.
Previous ZIP SHA-256: 33a1e96a9b07974a4cd9e624d5502f1d9dfa8169195617fcdae52268bfee9887.
Original v1.5.1 source tree preserved. New independent audio feature is opt-in.

## Actual local checks (Linux)
- New portable C++ continuity test: PASS. Preference backward compatibility,
  serialization of all modes, exact source clock/slot cap, black/last-verified
  composition for initial/gap/trailing/no-face and skipped slots, rejection of
  nonmonotonic slots, exact 240,000 samples for a five-second continuous 48 kHz
  PCM interval, audio-only mux arguments and metadata verification.
- New FFmpeg integration: PASS. Production frame composer, production WAV
  slicing and mux argument helpers; 75-source-slot / five-second synthetic
  session. Black and Freeze produced EXACT 75-frame MP4; video decode checked
  fallback colors in initial, missing, resumed and trailing slots. Compact
  produced EXACT 40 target frames with absent audio excluded. Full M4A audio
  encode and decode verified, including system and microphone test tones in
  target-missing interval and timing after target returns. No actual face
  recognition, desktop capture or music used.
- 12 original portable C++ regression suites: PASS (core, preferences,
  annotation, audio, region selector, freehand, stream, brush, interior fill,
  quality, capture compatibility, face timeline).
- Original synthetic face FFmpeg compaction/decode: PASS (45 of 75 slots).
- Original selector source guard and new Windows continuity UI/worker source
  guard: PASS. Source guards do not run Win32.
- 7 original OpenCV selection/build-recovery mocked tests: PASS.
- Shell syntax check: PASS. Package manifest and ZIP integrity checked.

## Windows acceptance not yet executed
No Windows/MSYS2 runtime, OpenCV libraries, real ONNX models, audio endpoints,
or Intel GPU are attached to the Linux test workspace. Actual Windows resource
and C++ compilation, model loading, real face detection/matching, dialog,
timers, hardware encoding, speaker/microphone capture and live early stop are
NOT confirmed. Verify on target hardware using Build_Face_Engine.cmd and
Build_and_Run.cmd; run test.bat, then FACE_TRACKING.md acceptance cases.
Real endpoint startup/dropout silence and slow inference are possible.
Continuous audio preserves the captured timeline, not sound a device failed
to capture. Source ZIP only (no EXE, models or FFmpeg binaries).
