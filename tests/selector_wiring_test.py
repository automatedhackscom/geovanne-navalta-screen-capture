"""Source-level guard for the Win32 adapter (which previously bypassed the
otherwise-correct portable rectangle state machine). Not a Windows GUI test."""
from pathlib import Path
root=Path(__file__).resolve().parent.parent
adapter=(root/"src/region_selector_win.hpp").read_text(encoding="utf-8")
main=(root/"src/main.cpp").read_text(encoding="utf-8")
# The old instant_ flag and mouse-up auto-confirm must not reappear.
assert "instant_" not in adapter
win_handler=adapter[adapter.index("LRESULT handleMessage("):]
up=win_handler[win_handler.index("case WM_LBUTTONUP:"):win_handler.index("case WM_CANCELMODE:")]
assert "coordinator_.onPointerUp(pt)" in up
assert "onKeyConfirm" not in up and "finishWith" not in up
assert "coordinator_.onKeyConfirm(rectangleEnterAction(ctrl,shift))" in win_handler
entry=main[main.index("void selectRegion(bool faceMode){"):main.index("HWND child(")]
assert "opts.showToolbar=true" in entry
assert "},false);" in entry and "!adjust" not in entry
assert "armNativeFrame(*g.armedJob,*g.armedGrabber,outcome)" in entry
print("PASS Win32 adapter route: mouse release only updates state; explicit Enter confirms; final outcome starts recording")
