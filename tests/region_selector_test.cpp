#include "../src/region_selector.hpp"
#include <cassert>
#include <iostream>

int main() {
    using namespace geo::region;

    // 1. Options normalization & hex color parsing
    {
        Options o;
        o.borderColor = 0x100CFE8u;
        o.borderThickness = 99;
        o.handleSize = 1;
        o.overlayOpacity = 255;
        auto n = normalized(o);
        assert(n.borderColor == 0x00CFE8u);
        assert(n.borderThickness == 4);
        assert(n.handleSize == 6);
        assert(n.overlayOpacity == 230);
        assert(hexColor(0x00CFE8u) == "#00CFE8");
        assert(parseHexColor("#38D9F5") == 0x38D9F5u);
        assert(parseHexColor("00cfe8") == 0x00CFE8u);
        assert(parseHexColor("not-a-color", 0x112233u) == 0x112233u);
    }

    // 2. Normalization in all 4 drag directions (including negative multi-monitor coords)
    {
        auto r1 = normalizeRect({100, 200}, {500, 450});
        auto r2 = normalizeRect({500, 450}, {100, 200});
        auto r3 = normalizeRect({500, 200}, {100, 450});
        auto r4 = normalizeRect({100, 450}, {500, 200});
        assert(r1 == r2 && r2 == r3 && r3 == r4);
        assert(r1.width() == 400 && r1.height() == 250);

        auto neg = normalizeRect({-400, -100}, {-1920, -900});
        assert(neg.left == -1920 && neg.top == -900 && neg.right == -400 && neg.bottom == -100);
        assert(neg.width() == 1520 && neg.height() == 800);
    }

    // 3. Minimum size & edge-crossing stability across all 8 handles
    {
        const Rect desktop{-1920, -1080, 1920, 1080};
        const Rect start{100, 100, 500, 400};

        // Top-left drag inward (cannot cross opposite edge)
        auto tl = resizeRect(start, Handle::TopLeft, 600, 600, desktop, kMinSize);
        assert(tl.right == start.right && tl.bottom == start.bottom);
        assert(tl.width() == kMinSize && tl.height() == kMinSize);

        // Top-left drag outward
        auto tlOut = resizeRect(start, Handle::TopLeft, -50, -30, desktop, kMinSize);
        assert(tlOut == Rect({50, 70, 500, 400}));

        // Top-center
        auto tc = resizeRect(start, Handle::TopCenter, 123, -40, desktop, kMinSize);
        assert(tc == Rect({100, 60, 500, 400}));

        // Top-right
        auto tr = resizeRect(start, Handle::TopRight, 100, 500, desktop, kMinSize);
        assert(tr.left == start.left && tr.bottom == start.bottom);
        assert(tr.right == 600 && tr.height() == kMinSize);

        // Middle-left
        auto ml = resizeRect(start, Handle::MiddleLeft, -60, 99, desktop, kMinSize);
        assert(ml == Rect({40, 100, 500, 400}));

        // Middle-right crossing left edge stops at minSize
        auto mr = resizeRect(start, Handle::MiddleRight, -900, -50, desktop, kMinSize);
        assert(mr.left == start.left && mr.top == start.top && mr.bottom == start.bottom);
        assert(mr.width() == kMinSize);

        // Bottom-left
        auto bl = resizeRect(start, Handle::BottomLeft, -20, 80, desktop, kMinSize);
        assert(bl == Rect({80, 100, 500, 480}));

        // Bottom-center
        auto bc = resizeRect(start, Handle::BottomCenter, 50, -900, desktop, kMinSize);
        assert(bc.left == start.left && bc.right == start.right && bc.top == start.top);
        assert(bc.height() == kMinSize);

        // Bottom-right
        auto br = resizeRect(start, Handle::BottomRight, 120, 150, desktop, kMinSize);
        assert(br == Rect({100, 100, 620, 550}));

        // Boundary clamping on resize
        auto clamped = resizeRect(start, Handle::BottomRight, 5000, 5000, desktop, kMinSize);
        assert(clamped.right == desktop.right && clamped.bottom == desktop.bottom);
        assert(clamped.left == start.left && clamped.top == start.top);
    }

    // 4. Moving preserves dimensions and clamps inside virtual desktop
    {
        const Rect desktop{-1920, -200, 1920, 1080};
        const Rect start{100, 100, 500, 400};
        auto moved = moveRect(start, -300, -150, desktop);
        assert(moved == Rect({-200, -50, 200, 250}));
        assert(moved.width() == 400 && moved.height() == 300);

        auto leftEdge = moveRect(start, -9999, 0, desktop);
        assert(leftEdge.left == desktop.left && leftEdge.width() == 400);

        auto rightEdge = moveRect(start, 9999, 9999, desktop);
        assert(rightEdge.right == desktop.right && rightEdge.bottom == desktop.bottom);
        assert(rightEdge.width() == 400 && rightEdge.height() == 300);
    }

    // 5. Handle hit-testing (larger invisible hit area, corners win over edges)
    {
        const Rect r{100, 100, 300, 250};
        const int hitSize = 20;
        assert(hitTestHandles(r, {100, 100}, hitSize) == Handle::TopLeft);
        assert(hitTestHandles(r, {92, 92}, hitSize) == Handle::TopLeft); // inside hit area, outside border
        assert(hitTestHandles(r, {200, 100}, hitSize) == Handle::TopCenter);
        assert(hitTestHandles(r, {300, 100}, hitSize) == Handle::TopRight);
        assert(hitTestHandles(r, {100, 175}, hitSize) == Handle::MiddleLeft);
        assert(hitTestHandles(r, {300, 175}, hitSize) == Handle::MiddleRight);
        assert(hitTestHandles(r, {100, 250}, hitSize) == Handle::BottomLeft);
        assert(hitTestHandles(r, {200, 250}, hitSize) == Handle::BottomCenter);
        assert(hitTestHandles(r, {300, 250}, hitSize) == Handle::BottomRight);
        assert(hitTestHandles(r, {200, 175}, hitSize) == Handle::None);
    }

    // 6. Toolbar & dimension label positioning near desktop boundaries
    {
        const Rect desktop{0, 0, 1920, 1080};
        const Rect normal{200, 200, 1480, 920};
        auto tb = computeToolbarLayout(normal, desktop, 1.0, true);
        assert(tb.buttons.size() == 4);
        assert(tb.bounds.top >= normal.bottom);
        assert(tb.bounds.right <= desktop.right && tb.bounds.bottom <= desktop.bottom);
        assert(tb.hitTest({tb.buttons[0].rect.left + 2, tb.buttons[0].rect.top + 2}) == Action::Capture);
        assert(tb.hitTest({tb.buttons[1].rect.left + 2, tb.buttons[1].rect.top + 2}) == Action::CaptureCopy);
        assert(tb.hitTest({tb.buttons[2].rect.left + 2, tb.buttons[2].rect.top + 2}) == Action::SelectOnly);
        assert(tb.hitTest({tb.buttons[3].rect.left + 2, tb.buttons[3].rect.top + 2}) == Action::Cancel);

        // Near bottom edge -> toolbar flips above selection
        const Rect nearBottom{500, 900, 1200, 1075};
        auto tbUp = computeToolbarLayout(nearBottom, desktop, 1.5, true);
        assert(tbUp.bounds.bottom <= nearBottom.top);
        assert(tbUp.bounds.top >= desktop.top);
        assert(tbUp.bounds.right <= desktop.right);

        // Disabled toolbar returns empty
        auto tbOff = computeToolbarLayout(normal, desktop, 1.0, false);
        assert(tbOff.buttons.empty());

        // Dimension label flips below when selection touches top edge
        auto lblTop = computeDimensionLabelRect({100, 2, 500, 300}, desktop, 120, 24, 8);
        assert(lblTop.top >= 300);
        auto lblNormal = computeDimensionLabelRect({100, 200, 500, 500}, desktop, 120, 24, 8);
        assert(lblNormal.bottom <= 200);
    }

    // 7. Dimension text formatting & odd-dimension detection
    {
        Rect even{10, 20, 1290, 740};
        assert(!hasOddDimensions(even));
        assert(formatDimensionText(even, false) == L"1280 \u00D7 720 px");
        assert(formatDimensionText(even, true) == L"1280 \u00D7 720 px  (10, 20)");
        Rect odd{10, 20, 1291, 740};
        assert(hasOddDimensions(odd));
    }

    // 8. State machine full interactive lifecycle
    {
        SelectorModel m;
        const Rect desktop{-1280, 0, 1920, 1080};
        m.begin(desktop, Options{}, 1.25);
        assert(m.state() == State::Idle);
        assert(!m.hasSelection());

        // Tiny drag rejected -> stays Idle
        assert(m.onPointerDown({100, 100}));
        assert(m.state() == State::Creating);
        assert(m.onPointerMove({110, 110}));
        assert(m.onPointerUp({110, 110}));
        assert(m.state() == State::Idle);
        assert(!m.hasSelection());

        // Reverse-direction valid drag -> transitions to Selected (NOT Confirming!)
        assert(m.onPointerDown({800, 600}));
        assert(m.onPointerMove({200, 200}));
        assert(m.onPointerUp({200, 200}));
        assert(m.state() == State::Selected);
        assert(m.hasSelection());
        assert(m.selection() == Rect({200, 200, 800, 600}));

        // Move selection inside interior
        assert(m.onPointerDown({500, 400}));
        assert(m.state() == State::Moving);
        assert(m.onPointerMove({400, 350}));
        assert(m.onPointerUp({400, 350}));
        assert(m.state() == State::Selected);
        assert(m.selection() == Rect({100, 150, 700, 550}));

        // Resize bottom-right handle
        assert(m.onPointerDown({700, 550}));
        assert(m.state() == State::Resizing);
        assert(m.activeHandle() == Handle::BottomRight);
        assert(m.onPointerMove({820, 670}));
        assert(m.onPointerUp({820, 670}));
        assert(m.state() == State::Selected);
        assert(m.selection() == Rect({100, 150, 820, 670}));

        // Keyboard move & resize
        assert(m.onKeyMove(10, -10));
        assert(m.selection() == Rect({110, 140, 830, 660}));
        assert(m.onKeyResize(-20, 40));
        assert(m.selection() == Rect({110, 140, 810, 700}));

        // Capture-loss recovery during drag
        assert(m.onPointerDown({400, 400}));
        assert(m.state() == State::Moving);
        m.onMouseCaptureLost();
        assert(m.state() == State::Selected);

        // Confirm via Capture + Copy; duplicate confirm rejected
        assert(m.requestConfirm(Action::CaptureCopy));
        assert(m.state() == State::Confirming);
        assert(m.confirmedAction() == Action::CaptureCopy);
        assert(!m.requestConfirm(Action::Capture));
        assert(!m.requestCancel());
        assert(!m.onPointerDown({0, 0}));

        // Cancel flow
        m.begin(desktop, Options{}, 1.0);
        assert(m.requestCancel());
        assert(m.state() == State::Cancelled);
        assert(m.confirmedAction() == Action::Cancel);

        // Restore last selection option
        Options restoreOpts;
        restoreOpts.restoreLastSelection = true;
        m.begin(desktop, restoreOpts, 1.0, {-500, 100, 300, 500});
        assert(m.state() == State::Selected);
        assert(m.selection() == Rect({-500, 100, 300, 500}));

        // Display change shrinking bounds clips overlapping or clears out-of-bounds selection cleanly
        m.updateBounds({0, 0, 100, 100});
        assert(m.state() == State::Idle && !m.hasSelection());
        m.begin(desktop, restoreOpts, 1.0, {-500, 0, 300, 500});
        m.updateBounds({0, 0, 100, 100});
        assert(m.selection() == Rect({0, 0, 100, 100}));
        m.updateBounds({0, 0, 20, 20});
        assert(m.state() == State::Idle && !m.hasSelection());
    }


    // 9. v1.3.1 ButtonPressed state, release-off cancellation, single dispatch, and debug defaults
    {
        Options defaultOpts;
        assert(!defaultOpts.debugMode && !defaultOpts.debugVisual);
        SelectorModel m;
        const Rect desktop{0, 0, 1920, 1080};
        m.begin(desktop, defaultOpts, 1.0);
        m.onPointerDown({200, 200});
        m.onPointerUp({1000, 700});
        assert(m.state() == State::Selected);
        const auto& tb = m.toolbar();
        assert(tb.buttons.size() == 4);
        Point capturePt{tb.buttons[0].rect.left + 4, tb.buttons[0].rect.top + 4};
        Rect beforeMove = m.selection();

        // Press Capture -> ButtonPressed; moving cursor away must NOT move selection
        assert(m.onPointerDown(capturePt));
        assert(m.state() == State::ButtonPressed);
        assert(m.pressedAction() == Action::Capture);
        assert(m.onPointerMove({400, 400}));
        assert(m.selection() == beforeMove);
        // Release outside button -> returns to Selected without confirming
        assert(m.onPointerUp({400, 400}));
        assert(m.state() == State::Selected);
        assert(m.confirmedAction() == Action::None);

        // Press Capture -> capture lost -> safely resets to Selected without confirming
        assert(m.onPointerDown(capturePt));
        assert(m.state() == State::ButtonPressed);
        m.onMouseCaptureLost();
        assert(m.state() == State::Selected);
        assert(m.pressedAction() == Action::None);

        // Press and release on Capture -> confirms exactly once
        assert(m.onPointerDown(capturePt));
        assert(m.onPointerUp(capturePt));
        assert(m.state() == State::Confirming);
        assert(m.confirmedAction() == Action::Capture);
        assert(!m.onPointerDown(capturePt));
    }

    // 10. v1.3.2 Reproduction of old ReleaseCapture-before-onPointerUp ordering defect
    {
        SelectorModel legacy;
        const Rect desktop{0, 0, 1920, 1080};
        legacy.begin(desktop, Options{}, 1.0);
        legacy.onPointerDown({200, 200});
        legacy.onPointerUp({1000, 700});
        Point capPt{legacy.toolbar().buttons[0].rect.left + 4,
                    legacy.toolbar().buttons[0].rect.top + 4};
        assert(legacy.onPointerDown(capPt));
        assert(legacy.state() == State::ButtonPressed);
        // Old bug: ReleaseCapture() synchronously fired WM_CAPTURECHANGED -> onMouseCaptureLost()
        // BEFORE onPointerUp(capPt) ran, wiping pressedAction_!
        legacy.onMouseCaptureLost();
        assert(legacy.state() == State::Selected);
        assert(legacy.pressedAction() == Action::None);
        legacy.onPointerUp(capPt);
        assert(legacy.confirmedAction() == Action::None); // Action was lost!
    }

    // 11. v1.3.2 Production PointerEventCoordinator with synchronous capture-change reentrancy
    auto makeBtnCenter = [](const ToolbarButton& b) {
        return Point{(b.rect.left + b.rect.right) / 2, (b.rect.top + b.rect.bottom) / 2};
    };
    const Action kAllActions[4] = {Action::Capture, Action::CaptureCopy, Action::SelectOnly, Action::Cancel};
    for (int i = 0; i < 4; ++i) {
        SelectorModel m;
        PointerEventCoordinator coord(m);
        bool captured = false;
        int terminalCount = 0;
        TerminalResult got{};
        int syncCaptureCallbacks = 0;

        CoordinatorHooks hooks;
        hooks.acquireCapture = [&]() { captured = true; return true; };
        hooks.isCaptureOwned = [&]() { return captured; };
        hooks.releaseCapture = [&]() {
            if (captured) {
                captured = false;
                ++syncCaptureCallbacks;
                // Simulate Win32 synchronous WM_CAPTURECHANGED reentering the window proc!
                coord.onCaptureChanged(false);
            }
        };
        hooks.onTerminal = [&](const TerminalResult& r) {
            ++terminalCount;
            got = r;
            // Reentrant capture change / duplicate up during terminal cleanup must be harmless
            coord.onCaptureChanged(false);
            coord.onPointerUp({0, 0});
        };

        m.begin({0, 0, 1920, 1080}, Options{}, 1.0);
        coord.beginSession(static_cast<uint64_t>(i + 1), std::move(hooks));
        assert(coord.onPointerDown({200, 200}));
        assert(coord.onPointerUp({1000, 700})); // Creating -> Selected with NO prior Move!
        assert(m.state() == State::Selected);
        assert(m.selection() == Rect({200, 200, 1000, 700}));
        assert(!captured);

        Point btnPt = makeBtnCenter(m.toolbar().buttons[static_cast<size_t>(i)]);
        assert(coord.onPointerDown(btnPt));
        assert(m.state() == State::ButtonPressed);
        assert(captured);
        assert(coord.onPointerUp(btnPt));
        // Even though releaseCapture synchronously fired onCaptureChanged(false),
        // the button action MUST have been committed and dispatched exactly once!
        assert(terminalCount == 1);
        assert(got.action == kAllActions[i]);
        if (kAllActions[i] != Action::Cancel) {
            assert(got.confirmed());
            assert(got.rect == Rect({200, 200, 1000, 700}));
        }
        assert(!captured);
        assert(syncCaptureCallbacks >= 2);
        // Duplicate release after terminal must be ignored
        assert(!coord.onPointerUp(btnPt));
        assert(terminalCount == 1);
    }

    // 12. v1.3.2 Toolbar gap, release-on-different-button, external loss, acquire failure, final pos
    {
        SelectorModel m;
        PointerEventCoordinator coord(m);
        bool captured = false;
        bool failAcquire = false;
        int terminalCount = 0;

        CoordinatorHooks hooks;
        hooks.acquireCapture = [&]() { if (failAcquire) return false; captured = true; return true; };
        hooks.isCaptureOwned = [&]() { return captured; };
        hooks.releaseCapture = [&]() { if (captured) { captured = false; coord.onCaptureChanged(false); } };
        hooks.onTerminal = [&](const TerminalResult&) { ++terminalCount; };

        m.begin({0, 0, 1920, 1080}, Options{}, 1.0);
        coord.beginSession(99, std::move(hooks));
        coord.onPointerDown({200, 200});
        coord.onPointerUp({1000, 700});
        const Rect sel0 = m.selection();

        // Clicking inside toolbar gap is neutral (must NOT start Creating)
        Point gapPt{m.toolbar().buttons[0].rect.right + 1, m.toolbar().buttons[0].rect.top + 5};
        assert(m.hitTest(gapPt).zone == HitZone::ToolbarGap);
        assert(!coord.onPointerDown(gapPt));
        assert(m.state() == State::Selected && m.selection() == sel0);

        // Press on Capture, release on Cancel -> does NOT confirm either
        Point capPt = makeBtnCenter(m.toolbar().buttons[0]);
        Point cancelPt = makeBtnCenter(m.toolbar().buttons[3]);
        assert(coord.onPointerDown(capPt));
        assert(coord.onPointerUp(cancelPt));
        assert(terminalCount == 0 && m.state() == State::Selected);

        // External capture loss cancels pending button without dispatch
        assert(coord.onPointerDown(capPt));
        captured = false;
        coord.onCaptureChanged(false);
        assert(m.state() == State::Selected && m.pressedAction() == Action::None);
        assert(terminalCount == 0);

        // Capture acquisition failure recovers cleanly
        failAcquire = true;
        assert(coord.onPointerDown(capPt));
        assert(m.state() == State::Selected && m.pressedAction() == Action::None);
        failAcquire = false;

        // Final pointer position applied on Move & Resize with NO prior onPointerMove
        assert(coord.onPointerDown({500, 400}));
        assert(m.state() == State::Moving);
        assert(coord.onPointerUp({600, 450}));
        assert(m.selection() == Rect({300, 250, 1100, 750}));

        assert(coord.onPointerDown({1100, 750}));
        assert(m.state() == State::Resizing);
        assert(coord.onPointerUp({1200, 800}));
        assert(m.selection() == Rect({300, 250, 1200, 800}));

        // CancelMode cancels active drag cleanly
        assert(coord.onPointerDown({500, 400}));
        coord.onCancelMode();
        assert(m.state() == State::Selected && !captured);
    }
    // v1.4.0: default rectangle creation/move/resize must NEVER dispatch
    // recording until the explicit Enter or Capture toolbar command.
    for(bool copy:{false,true}){
        SelectorModel m;PointerEventCoordinator coord(m);
        bool captured=false;int terminal=0;TerminalResult result{};
        CoordinatorHooks hooks;
        hooks.acquireCapture=[&]{captured=true;return true;};
        hooks.isCaptureOwned=[&]{return captured;};
        hooks.releaseCapture=[&]{captured=false;coord.onCaptureChanged(false);};
        hooks.onTerminal=[&](const TerminalResult& r){++terminal;result=r;};
        m.begin({-1920,-100,1920,1080},Options{},1.0);
        coord.beginSession(140,std::move(hooks));
        assert(!coord.onKeyConfirm(rectangleEnterAction(false,false))); // idle Enter
        assert(coord.onPointerDown({-600,100}));
        assert(!coord.onKeyConfirm(rectangleEnterAction(false,false))); // mid-drag Enter
        assert(coord.onPointerUp({-200,400}));
        assert(terminal==0&&!captured&&m.state()==State::Selected);
        assert(coord.onPointerDown({-400,250})&&m.state()==State::Moving);
        assert(coord.onPointerUp({-300,300}));
        assert((m.selection()==Rect{-500,150,-100,450}));
        assert(terminal==0&&!captured&&m.state()==State::Selected);
        assert(coord.onPointerDown({-100,450})&&m.state()==State::Resizing);
        assert(coord.onPointerUp({0,500}));
        assert((m.selection()==Rect{-500,150,0,500}));
        assert(terminal==0&&!captured&&m.state()==State::Selected);
        assert(m.onKeyMove(10,-10));
        assert(m.onKeyResize(20,30));
        Rect finalRect=m.selection();
        assert(coord.onKeyConfirm(rectangleEnterAction(copy,copy)));
        assert(terminal==1&&result.rect==finalRect);
        assert(result.action==(copy?Action::CaptureCopy:Action::Capture));
        assert(!coord.onKeyConfirm(rectangleEnterAction(false,false)));
        assert(terminal==1);
    }
    assert(rectangleEnterAction(true,false)==Action::Capture);
    assert(rectangleEnterAction(false,true)==Action::Capture);
    std::cout << "Region selector tests passed: options, normalization, 8-handle resize, edge crossing, "
                 "minimum size, move/clamp, hit-testing, toolbar/label layout, multi-monitor negative coords, "
                 "keyboard adjustments, capture-loss recovery, restore, and state machine.\n";
    return 0;
}
