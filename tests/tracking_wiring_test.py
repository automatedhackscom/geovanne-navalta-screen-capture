"""Source-level integration checks; does not compile Win32 or run real AI inference."""
from pathlib import Path
r=Path(__file__).resolve().parents[1]/"src"
main=(r/"main.cpp").read_text()
engine=(r/"face_engine.cpp").read_text()
worker=(r/"face_worker.inl").read_text()
win=(r/"face_win.hpp").read_text()
options=(r/"tracking_core.hpp").read_text()
rc=(r/"app.rc").read_text()
prefs=(r/"preferences.hpp").read_text()
for name in ("CONF","SIM","INTERVAL","LOST","RESUME","SIZE","SMOOTH","OBJ","BUFFER","MAXSIDE","KIND","DURATION","PROFILE","SLOT","REACQUIRE","MULTIANGLE","OCCLUSION","DIAG","ADAPT","SCENE","CROP","ALL","MULTI","BACKEND","FPS","QUEUE","DEBOUNCE","MARGIN","SEARCH","MANUAL"):
    symbol="IDC_TRACK_"+name
    assert symbol in rc and symbol in main,symbol
for key in ("confidence","similarity","minSize","interval","lostMs","resumeMs","objectScore","smoothing","bufferMs","maxSide","durationMode","kind","profile","profileSlot","reacquire","multiAngle","occlusion","diagnostics","adaptive","scene","crop","all","multi","backend","fpsMode","queueMs","sceneDebounceMs","margin","activeSearchSec","manualCapSec"):
    assert prefs.count('"track_'+key+'"')==2,key
for symbol in ("geo_track_configure","geo_track_select","geo_track_objects","geo_track_match","geo_track_profile","geo_track_performance_v154","geo_track_warmup_v154","geo_track_match_v154"):
    assert symbol in engine and symbol in win,symbol
assert "selectMany(targets.faces)" in main and "selectObjects(job.firstFrame" in main
assert "job.faceEngine->loadProfile" in main and "saveProfile" in worker
assert "j.tracking.all?track.matched==track.total" in worker
assert "gate.update(verified" in worker and "pre.flush(actual" in worker and "sceneDelta(frame" in worker
assert "geo::tracking::cropFrame" in worker and "durationPolicy.wallProgress" in worker
assert "streamCfg.duration=fullVideo?wallLimit" in worker
assert "geo::face::separateAudio(mode)" in worker and "BlackSeparate" in (r/"face_continuity.hpp").read_text()
assert "CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE" in main
assert "cv::matchTemplate" in engine and "lastIdentity" in engine and "cv::ocl::haveOpenCL" in engine
assert "pump.thread=std::thread" in worker and "samples.pop(sample)" in worker and "pump.join()" in worker
assert "trackTimestamp(frame" in worker and "freshSample(sample.captured" in worker and "gate.update(verified,sourceMs" in worker
assert "j.faceEngine->warmup()" in worker and worker.index("j.faceEngine->warmup()")<worker.index("int64_t origin=")
assert "presetFor(o)" in main and "writeVerifiedPreferences" in main and "g.faceFrames.load()/double(g.trackFps)" in main
print("PASS tracking settings, persisted preferences, ABI, selection, profiles, target gate, buffer/timing/crop/scene, diagnostics and audio routing")
