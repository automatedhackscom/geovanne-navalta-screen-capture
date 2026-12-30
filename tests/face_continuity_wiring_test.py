"""Source-level guard for new Win32 preference and worker routes, not a GUI test."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
main=(root/"src/main.cpp").read_text()
worker=(root/"src/face_worker.inl").read_text()
rc=(root/"src/app.rc").read_text()
assert "IDD_FACE_OPTIONS DIALOGEX" in rc and "IDC_FACE_AUDIO_CONTINUE" in rc and "IDC_FACE_FALLBACK" in rc
assert "g.preferences.tracking=candidate.opts;g.preferences.faceContinuity=candidate.audio" in main
assert "persistPreferences(true)" in main and "g.preferences=old;" in main
assert "g.armedJob->faceContinuity=geo::face::continuityMode" in main
assert "g.faceStopClock.store(geo::qpc100ns())" in main
assert "g.trackWallProgress?session:elapsed" in main
assert "case PLAY_AUDIO:" in main and "g.latestAudioOnly?geo::Output::File:outputMode()" in main
assert "audio->start();origin=audio->origin();" in worker
assert "fullVideo&&!pre.capacity()&&!queue->push(actual,{})" in worker
assert "composer.fillUntil(finalOutputSlots.load(),emit)" in worker
assert "fullVideo?geo::face::fullTimeline(totalSlots):timeline" in worker
assert "geo::face::audioOnlyArgs(paths,totalSlots" in worker
assert "continuousVerified=true;r->audioFile=continuousFile;" in worker
assert "r->success=true;r->audioOnly=true;r->file=continuousFile" in worker
assert "const auto durationPolicy=geo::tracking::duration(j.tracking,j.cfg.duration,fps,keepAudio);" in worker
print("PASS Windows face-dialog, persisted preferences, independent clock, output routing and audio-only recovery wiring")
