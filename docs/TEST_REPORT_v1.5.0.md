# v1.5.0 test report — 2026-12-29
Baseline: Geo_Instant_Screen_Capture_Windows_v1.4.0.zip
SHA-256: e677748f3ddb6c0fb9737a5cb4231480186ecac776cbdd5d1f93fdba7350d976
Original archive preserved unchanged; updated into a separate project directory.

## Executed in Linux
- 12/12 portable C++20 suites PASS: core, preferences, annotation, audio, region selector, legacy freehand, stream queue, brush, interior fill, quality, capture compatibility, new face timeline.
- Python selector wiring source guard PASS (mouse release stays nonterminal; user explicitly confirms before recording; both visible modes use the adjustable rectangle).
- New timeline test PASS: accepts strictly monotonic selected slots, merges contiguous intervals, exact five selected PCM segments in order, excludes all absent segments.
- New real FFmpeg synthetic integration PASS: source 75 slots/5 seconds, selected 45 output frames/3 seconds, H.264 + AAC, exact frame count, source tone on absent intervals excluded, full decode succeeds. Uses the production stream/mux args, timeline and audio-cut code; synthetic decisions, NOT AI detection.
- Prior reports are archived under docs and must not be mistaken for current runs.

## Not run
- Windows x64 UCRT64 executable build, resource compilation, Win32 header test, optional OpenCV DLL build, model acquisition/loading and real AI inference: NOT RUN (Linux host; no Windows cross compiler, OpenCV development libraries or model binaries).
- Actual target selection, reacquisition, matching false-positive rate, real pause/resume latency, WASAPI capture, Windows hardware encoding, high DPI/monitor and live video: NOT RUN.
- Face detection and face matching are source implementations, not runtime-verified. No Windows EXE or model binaries included. The setup scripts have not been executed on Windows.
- See FACE_TRACKING.md for Windows acceptance and performance limitations.
