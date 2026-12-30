# v1.5.4 AI Tracking — user guide

## Setup
Follow README.md. Keep the original two verified YuNet/SFace models locally and rebuild the new engine DLL. Object mode does not need a new model, but the original face engine build verifies both face models. The optional DLL requires OpenCV 5.x or a compatible 4.x with FaceDetectorYN/FaceRecognizerSF APIs; no live internet is required after dependencies are installed.

## Start
1. Pause authorized video on a clear target. Choose the normal audio input and duration.
2. Open **Face options**. Select tracking type, preset, desired thresholds, and optional features. Apply.
3. Click AI Face Tracking or AI Object Tracking (the same adaptive button). Draw and adjust the full search rectangle, then click Capture.
4. Face: click a green detected face; with Multi enabled click multiple boxes, then Enter. Object: drag a tight rectangle around each target in the snapshot and press Enter. Backspace removes the last object selection; Esc cancels. Maximum eight targets; no mixed face and object session.
5. Resume video. Use Ctrl+Shift+R or Stop & Save to finish. The search rectangle stays fixed; optional Smart Crop changes the **output view only**, not the search area.
6. For a saved profile choose Load saved profile and slot; the snapshot picker is bypassed. Fresh target means no profile write. Choose and save profile stores references locally on selection and after recording (learned views included).

## Settings
| Setting | Range / meaning |
|---|---|
| Face confidence | 10–99; detector score, not measured probability |
| Face similarity | 20–99; SFace cosine × 100; lower accepts more candidates but may recognize the wrong person |
| Detection interval | 16–1000 ms; effective interval is limited by selected capture FPS and inference time |
| AI max side | 480–1600 pixels; increase for small faces, higher CPU cost |
| Minimum size | 16–128 source pixels |
| Lost tolerance | 0–3000 ms; retains confirmation state for short absence and permits strict local appearance recovery |
| Confirm delay | 0–2000 ms; minimum consecutive match time |
| Object score | 40–99; normalized appearance match, not probability |
| Crop smoothing | 0–100; high value follows more slowly |
| Pre-buffer | 0–10000 ms, maximum 96 MiB RAM; older or skipped frames may be lost. Enabled pre-roll includes preceding frames even if target absent. It also preserves their corresponding audio in compact output. Default 0. The buffered frames use the full original rectangle, even if smart crop is enabled. |
| Auto reacquire | Full-region search on loss. If off, a lost target will not automatically return. |
| Learn verified angles | Learn up to 6 high-confidence reference embeddings, anchored to original selection; not independent identity verification |
| Short occlusion recovery | Briefly use strong local visual match from the previously recognized face; missing pixels are not accepted just because the timer has not expired. |
| Scene changes | Coarse visual difference triggers fresh recognition; not a guaranteed scene classifier. |
| Require ALL | All selected targets must match in the same sampled frame; default Any. |
| Adaptive | Varies inference resolution between 480 and configured maximum. May lower accuracy on small faces. Disable for fixed higher resolution. OpenCL path used only if available, may still run on CPU. |
| Live diagnostics | On-screen status outside the capture region where possible; if no room then restored-window status and log. Scores are strongest observed match, not individual identity probabilities. |

For missed faces start with Balanced, then try confidence 50–60, similarity 45–55, min size 16–24, max side 1280, lost tolerance 500–1000, confirm 0–150. Disable adaptive if small faces are still missed and the hardware can keep up. Change one value at a time. Lower scores can increase false matches; verify output on a known clip. High accuracy preset is stricter; it may miss weak detections more often.

## Performance and persistence
- Save and Apply performs atomic replacement and readback, then shows the per-user settings path. Close and reopen Face options or restart to confirm. Existing settings and profile location are retained. Preset names are derived from exact saved preset-controlled values; other settings remain independent.
- CPU (recommended): no OpenCL template processing. Auto benchmarks CPU vs OpenCL before capture; OpenCL requested still benchmarks stability and falls back if unavailable/slow. Face detector and SFace remain CPU; encoder selection is independent. An in-flight driver call cannot be forcibly interrupted.
- Capture FPS 15/30/60 (15 recommended initially); this is requested sampling/output rate, not a guarantee of actual capture or inference throughput.
- Max AI frame age 100–2000 ms: the capture queue is bounded (up to 24 frames, approximately 96 MiB, or one large frame). Overload evicts oldest frames; expired results are never accepted. Queue and pre-roll have separate memory budgets.
- Scene debounce 0–2000 ms suppresses repeated event notifications, not fresh recognition on suspicious changes.
- Rival margin 0–25: best SFace cosine score must exceed runner-up by this many percentage points. Start at 5; increasing reduces ambiguity but can miss more targets. These scores are not probabilities.
- Active search cap 0–1800 seconds (0 = original automatic max(300, duration x 5); minimum is requested active duration). Manual cap 60–1800 seconds. Elapsed mode keeps the original duration. 
- Adaptive resolution drops 80 px after 3 over-budget samples and restores 40 px after 20 fast samples. Start with CPU and 15 FPS, Balanced preset, 500 ms age, pre-buffer off. Use live diagnostics/log to decide whether to raise FPS or resolution.
- Exact source slots drive audio slicing. Compact mode still excludes absent/unverified/dropped slots; never invents target presence. If you need real elapsed duration instead, select elapsed + continuous black/freeze or separate M4A audio.
- Check the final log's async summary and output frame count. A shorter compact MP4 is expected when target is absent or throughput cannot keep up.

## Duration and audio
- Automatic: v1.5.2 behavior, active accepted video if compact, elapsed session if continuous audio.
- Active: count accepted video slots (including deliberately enabled pre-roll); search safety limit is custom or automatically max(300, duration × 5) seconds. With black/freeze continuous audio, final MP4 can be longer than accepted-video duration.
- Elapsed: selected duration is elapsed session limit (10–300 s). Compact output may be shorter.
- Manual: Ctrl+Shift+R / Stop & Save; configurable 60–1800 second safety cap for bounded WAV and disk usage. Not literally unlimited. Unsupported high-bandwidth audio formats may hit RIFF limits earlier.
- Audio OFF (continuity unchecked): compact selected frames and aligned audio (or no audio).
- Black / Freeze: full timeline, full WASAPI audio embedded, missing slots replaced by black or last accepted frame.
- Separate: compact video + matching audio and full continuous M4A. If no accepted video, M4A only.
- Black + separate and Freeze + separate: full MP4 with continuous audio, plus independently playable M4A. If MP4 fails, validated M4A can be recovered.
- Continuous options require System/Microphone/Both; DirectShow is not supported in tracking mode. Original non-tracking audio controls remain supported.

## Profiles, privacy and limitations
Saved profile files are under the app's local preferences directory. Five slots for each tracking type, explicitly saved; delete the selected slot using Delete saved profile. They contain small target appearance patches plus face embeddings where applicable. They are not encrypted. Do not share profiles without permission. No names are assigned, no external identity lookup, and no cloud service is used.

Appearance matching is not a semantic AI detector: it may fail when an object rotates, is highly occluded, changes scale drastically, or is very similar to another object. Do not assume target identity or complete capture. A full scene may contain other people. GPU encoder availability does not imply GPU-based face inference. Face inference uses YuNet/SFace; optional OpenCL accelerates template operations depending on the local OpenCV build. GDI capture and source quantization use selected 15/30/60 FPS output; inference can be slower, and frames can be skipped. Smart crop can soften detail because of interpolation.

## Windows acceptance checklist
- Build optional DLL; smoke must pass. Build main EXE; run test.bat. Check missing DLL/model errors fail safely.
- Face A -> face B -> face A, blurry/profile/distant face, rapid cuts, occlusion, repeated sessions. Compare detection settings and inspect confidence diagnostics. Test reacquisition off/on. Verify wrong faces are not accepted in the clip you use.
- Object: drag distinctive object, move/resize/leave/return; verify absence pause and correct reacquisition; repeat with similar distractor, scene change, two targets Any/All.
- Profile choose/save/load/delete: restart app, reload each type and slot; verify local file handling.
- Pre-roll 0/1000/5000 ms, with and without smart crop. Confirm source audio aligns and no unexpected buffered scenes. Larger resolutions reduce real buffer length.
- Active, elapsed, manual, stop while paused or scanning; all six audio options; both extra M4A modes; no-target case. Verify output frame count and audio using FFprobe/playback.
- Test usual Rectangle mouse-release behavior, move/resize, capture/copy, desktop and window recording, QSV/CPU fallback, quality enhancement, annotation, Base64 exports, high DPI and multi-monitor layouts.
- If anything fails, keep original v1.5.3 available and share the build or capture log.
