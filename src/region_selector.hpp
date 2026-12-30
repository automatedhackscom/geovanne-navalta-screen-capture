#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace geo::region {

inline constexpr int kMinSize = 32;
inline constexpr uint32_t kDefaultBorderColor = 0x00CFE8;
inline constexpr uint32_t kDefaultHandleColor = 0x38D9F5;
inline constexpr int kDefaultBorderWidth = 2;
inline constexpr int kDefaultHandleSize = 8;
inline constexpr int kDefaultOverlayOpacity = 135;

struct Options {
    uint32_t borderColor = kDefaultBorderColor;
    int borderThickness = kDefaultBorderWidth;
    int handleSize = kDefaultHandleSize;
    int overlayOpacity = kDefaultOverlayOpacity;
    bool showDimensions = true;
    bool showCoordinates = false;
    bool restoreLastSelection = false;
    bool showToolbar = true;
    bool debugMode = false;
    bool debugVisual = false;
    bool operator==(const Options&) const = default;
};

inline Options normalized(Options o) {
    o.borderColor &= 0xFFFFFFu;
    o.borderThickness = std::clamp(o.borderThickness, 1, 4);
    o.handleSize = std::clamp(o.handleSize, 6, 16);
    o.overlayOpacity = std::clamp(o.overlayOpacity, 40, 230);
    return o;
}

inline std::string hexColor(uint32_t rgb) {
    constexpr char digits[] = "0123456789ABCDEF";
    rgb &= 0xFFFFFFu;
    std::string out(7, '#');
    for (int i = 0; i < 6; ++i) {
        out[static_cast<size_t>(6 - i)] = digits[rgb & 0xFu];
        rgb >>= 4;
    }
    return out;
}

inline uint32_t parseHexColor(std::string_view text, uint32_t fallback = kDefaultBorderColor) {
    if (!text.empty() && text.front() == '#') text.remove_prefix(1);
    if (text.size() != 6) return fallback & 0xFFFFFFu;
    uint32_t value = 0;
    for (char c : text) {
        uint32_t digit = 0;
        if (c >= '0' && c <= '9') digit = static_cast<uint32_t>(c - '0');
        else if (c >= 'a' && c <= 'f') digit = static_cast<uint32_t>(10 + c - 'a');
        else if (c >= 'A' && c <= 'F') digit = static_cast<uint32_t>(10 + c - 'A');
        else return fallback & 0xFFFFFFu;
        value = (value << 4) | digit;
    }
    return value;
}

struct Point {
    int x = 0;
    int y = 0;
    bool operator==(const Point&) const = default;
};

struct Rect {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;

    int width() const { return right - left; }
    int height() const { return bottom - top; }
    bool empty() const { return right <= left || bottom <= top; }
    bool isValid(int minSize = kMinSize) const {
        return static_cast<int64_t>(right) - left >= minSize &&
               static_cast<int64_t>(bottom) - top >= minSize;
    }
    bool contains(Point p) const {
        return p.x >= left && p.x < right && p.y >= top && p.y < bottom;
    }
    bool operator==(const Rect&) const = default;
};

inline Rect normalizeRect(Point a, Point b) {
    return {std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x, b.x), std::max(a.y, b.y)};
}

inline Rect intersectRect(const Rect& a, const Rect& b) {
    Rect out{std::max(a.left, b.left), std::max(a.top, b.top),
             std::min(a.right, b.right), std::min(a.bottom, b.bottom)};
    if (out.right <= out.left || out.bottom <= out.top) return {};
    return out;
}

inline Rect clampRectInside(Rect r, const Rect& bounds) {
    r = normalizeRect({r.left, r.top}, {r.right, r.bottom});
    if (bounds.empty()) return r;
    r.left = std::clamp(r.left, bounds.left, bounds.right);
    r.right = std::clamp(r.right, bounds.left, bounds.right);
    r.top = std::clamp(r.top, bounds.top, bounds.bottom);
    r.bottom = std::clamp(r.bottom, bounds.top, bounds.bottom);
    return r;
}

inline Rect moveRect(Rect r, int dx, int dy, const Rect& bounds) {
    int w = r.width();
    int h = r.height();
    int64_t nl = static_cast<int64_t>(r.left) + dx;
    int64_t nt = static_cast<int64_t>(r.top) + dy;
    if (!bounds.empty()) {
        int maxW = bounds.width();
        int maxH = bounds.height();
        if (w >= maxW) {
            nl = bounds.left;
            w = maxW;
        } else {
            nl = std::clamp(nl, static_cast<int64_t>(bounds.left),
                            static_cast<int64_t>(bounds.right - w));
        }
        if (h >= maxH) {
            nt = bounds.top;
            h = maxH;
        } else {
            nt = std::clamp(nt, static_cast<int64_t>(bounds.top),
                            static_cast<int64_t>(bounds.bottom - h));
        }
    }
    return {static_cast<int>(nl), static_cast<int>(nt),
            static_cast<int>(nl + w), static_cast<int>(nt + h)};
}

enum class State {
    Idle,
    Creating,
    Selected,
    Moving,
    Resizing,
    ButtonPressed,
    Confirming,
    Cancelled
};

inline const char* stateName(State s) {
    switch (s) {
        case State::Idle:          return "Idle";
        case State::Creating:      return "Creating";
        case State::Selected:      return "Selected";
        case State::Moving:        return "Moving";
        case State::Resizing:      return "Resizing";
        case State::ButtonPressed: return "ButtonPressed";
        case State::Confirming:    return "Confirming";
        case State::Cancelled:     return "Cancelled";
    }
    return "Unknown";
}

enum class Handle {
    None,
    TopLeft,
    TopCenter,
    TopRight,
    MiddleLeft,
    MiddleRight,
    BottomLeft,
    BottomCenter,
    BottomRight
};

enum class Action {
    None,
    Capture,
    CaptureCopy,
    SelectOnly,
    Cancel
};

// Enter is an explicit record confirmation, regardless of ordinary
// modifiers. Select Only remains available as its existing toolbar action.
constexpr Action rectangleEnterAction(bool ctrl,bool shift){
    return ctrl&&shift?Action::CaptureCopy:Action::Capture;
}

inline const char* handleName(Handle h) {
    switch (h) {
        case Handle::None:         return "None";
        case Handle::TopLeft:      return "TopLeft";
        case Handle::TopCenter:    return "TopCenter";
        case Handle::TopRight:     return "TopRight";
        case Handle::MiddleLeft:   return "MiddleLeft";
        case Handle::MiddleRight:  return "MiddleRight";
        case Handle::BottomLeft:   return "BottomLeft";
        case Handle::BottomCenter: return "BottomCenter";
        case Handle::BottomRight:  return "BottomRight";
    }
    return "Unknown";
}

inline const char* actionName(Action a) {
    switch (a) {
        case Action::None:        return "None";
        case Action::Capture:     return "Capture";
        case Action::CaptureCopy: return "CaptureCopy";
        case Action::SelectOnly:  return "SelectOnly";
        case Action::Cancel:      return "Cancel";
    }
    return "Unknown";
}

inline bool hasLeftEdge(Handle h) {
    return h == Handle::TopLeft || h == Handle::MiddleLeft || h == Handle::BottomLeft;
}
inline bool hasRightEdge(Handle h) {
    return h == Handle::TopRight || h == Handle::MiddleRight || h == Handle::BottomRight;
}
inline bool hasTopEdge(Handle h) {
    return h == Handle::TopLeft || h == Handle::TopCenter || h == Handle::TopRight;
}
inline bool hasBottomEdge(Handle h) {
    return h == Handle::BottomLeft || h == Handle::BottomCenter || h == Handle::BottomRight;
}

inline Rect resizeRect(const Rect& start, Handle handle, int dx, int dy,
                       const Rect& bounds, int minSize = kMinSize) {
    if (handle == Handle::None) return start;
    minSize = std::max(1, minSize);
    int left = start.left;
    int top = start.top;
    int right = start.right;
    int bottom = start.bottom;

    if (hasLeftEdge(handle)) {
        int maxLeft = right - minSize;
        int minLeft = bounds.empty() ? (left + dx) : bounds.left;
        left = std::clamp(static_cast<int>(static_cast<int64_t>(start.left) + dx),
                          std::min(minLeft, maxLeft), maxLeft);
    } else if (hasRightEdge(handle)) {
        int minRight = left + minSize;
        int maxRight = bounds.empty() ? (right + dx) : bounds.right;
        right = std::clamp(static_cast<int>(static_cast<int64_t>(start.right) + dx),
                           minRight, std::max(minRight, maxRight));
    }

    if (hasTopEdge(handle)) {
        int maxTop = bottom - minSize;
        int minTop = bounds.empty() ? (top + dy) : bounds.top;
        top = std::clamp(static_cast<int>(static_cast<int64_t>(start.top) + dy),
                         std::min(minTop, maxTop), maxTop);
    } else if (hasBottomEdge(handle)) {
        int minBottom = top + minSize;
        int maxBottom = bounds.empty() ? (bottom + dy) : bounds.bottom;
        bottom = std::clamp(static_cast<int>(static_cast<int64_t>(start.bottom) + dy),
                            minBottom, std::max(minBottom, maxBottom));
    }

    if (!bounds.empty()) {
        if (left < bounds.left) left = bounds.left;
        if (top < bounds.top) top = bounds.top;
        if (right > bounds.right) right = bounds.right;
        if (bottom > bounds.bottom) bottom = bounds.bottom;
    }
    return {left, top, right, bottom};
}

inline Point handleCenter(const Rect& r, Handle h) {
    int mx = r.left + r.width() / 2;
    int my = r.top + r.height() / 2;
    switch (h) {
        case Handle::TopLeft:      return {r.left, r.top};
        case Handle::TopCenter:    return {mx, r.top};
        case Handle::TopRight:     return {r.right, r.top};
        case Handle::MiddleLeft:   return {r.left, my};
        case Handle::MiddleRight:  return {r.right, my};
        case Handle::BottomLeft:   return {r.left, r.bottom};
        case Handle::BottomCenter: return {mx, r.bottom};
        case Handle::BottomRight:  return {r.right, r.bottom};
        default:                   return {mx, my};
    }
}

inline Rect centeredSquare(Point c, int size) {
    int half = size / 2;
    return {c.x - half, c.y - half, c.x - half + size, c.y - half + size};
}

inline Rect handleVisualRect(const Rect& r, Handle h, int size) {
    return centeredSquare(handleCenter(r, h), std::max(2, size));
}

inline Rect handleHitRect(const Rect& r, Handle h, int hitSize) {
    return centeredSquare(handleCenter(r, h), std::max(8, hitSize));
}

inline const Handle* allHandles() {
    static constexpr Handle kHandles[8] = {
        Handle::TopLeft, Handle::TopRight, Handle::BottomLeft, Handle::BottomRight,
        Handle::TopCenter, Handle::MiddleLeft, Handle::MiddleRight, Handle::BottomCenter
    };
    return kHandles;
}

inline Handle hitTestHandles(const Rect& r, Point p, int hitSize) {
    if (!r.isValid(1)) return Handle::None;
    // Check corners before edges so small rectangles stay diagonally resizable.
    const Handle* hs = allHandles();
    for (int i = 0; i < 8; ++i) {
        if (handleHitRect(r, hs[i], hitSize).contains(p)) return hs[i];
    }
    return Handle::None;
}

struct ToolbarButton {
    Action action = Action::None;
    Rect rect{};
    const wchar_t* label = L"";
};

struct ToolbarLayout {
    Rect bounds{};
    std::vector<ToolbarButton> buttons;

    Action hitTest(Point p) const {
        for (const auto& b : buttons) {
            if (b.rect.contains(p)) return b.action;
        }
        return Action::None;
    }
};

inline int scalePx(int px, double dpiScale) {
    return std::max(1, static_cast<int>(std::lround(px * std::clamp(dpiScale, 1.0, 4.0))));
}

inline ToolbarLayout computeToolbarLayout(const Rect& sel, const Rect& bounds,
                                          double dpiScale, bool enabled) {
    ToolbarLayout layout;
    if (!enabled || !sel.isValid(kMinSize)) return layout;

    const int gap = scalePx(8, dpiScale);
    const int padX = scalePx(8, dpiScale);
    const int padY = scalePx(6, dpiScale);
    const int btnH = scalePx(30, dpiScale);
    const int btnGap = scalePx(6, dpiScale);

    struct Def { Action action; const wchar_t* label; int baseW; };
    static constexpr Def kDefs[4] = {
        {Action::Capture,     L"Capture",        80},
        {Action::CaptureCopy, L"Capture + Copy", 122},
        {Action::SelectOnly,  L"Select Only",    94},
        {Action::Cancel,      L"Cancel",         72}
    };

    int totalW = padX * 2;
    for (int i = 0; i < 4; ++i) {
        totalW += scalePx(kDefs[i].baseW, dpiScale);
        if (i < 3) totalW += btnGap;
    }
    int totalH = btnH + padY * 2;

    // Align near the bottom-right corner of the selection; flip above if needed.
    int x = sel.right - totalW;
    int y = sel.bottom + gap;
    if (!bounds.empty()) {
        if (y + totalH > bounds.bottom) {
            int above = sel.top - gap - totalH;
            if (above >= bounds.top) {
                y = above;
            } else {
                y = std::max(bounds.top, bounds.bottom - totalH - gap);
            }
        }
        x = std::clamp(x, bounds.left + 4, std::max(bounds.left + 4, bounds.right - totalW - 4));
        y = std::clamp(y, bounds.top + 4, std::max(bounds.top + 4, bounds.bottom - totalH - 4));
    }

    layout.bounds = {x, y, x + totalW, y + totalH};
    int bx = x + padX;
    int by = y + padY;
    for (int i = 0; i < 4; ++i) {
        int bw = scalePx(kDefs[i].baseW, dpiScale);
        layout.buttons.push_back({kDefs[i].action, {bx, by, bx + bw, by + btnH}, kDefs[i].label});
        bx += bw + btnGap;
    }
    return layout;
}

inline Rect computeDimensionLabelRect(const Rect& sel, const Rect& bounds,
                                      int labelW, int labelH, int gap) {
    int x = sel.left;
    int y = sel.top - gap - labelH;
    if (!bounds.empty()) {
        if (y < bounds.top) {
            int below = sel.bottom + gap;
            if (below + labelH <= bounds.bottom) {
                y = below;
            } else {
                y = sel.top + gap;
            }
        }
        x = std::clamp(x, bounds.left + 4, std::max(bounds.left + 4, bounds.right - labelW - 4));
        y = std::clamp(y, bounds.top + 4, std::max(bounds.top + 4, bounds.bottom - labelH - 4));
    }
    return {x, y, x + labelW, y + labelH};
}

inline std::wstring formatDimensionText(const Rect& sel, bool showCoordinates) {
    std::wstring s = std::to_wstring(sel.width()) + L" \u00D7 " +
                     std::to_wstring(sel.height()) + L" px";
    if (showCoordinates) {
        s += L"  (" + std::to_wstring(sel.left) + L", " + std::to_wstring(sel.top) + L")";
    }
    return s;
}

inline bool hasOddDimensions(const Rect& sel) {
    return (sel.width() % 2 != 0) || (sel.height() % 2 != 0);
}

enum class HitZone { Outside, Inside, Handle, Button, ToolbarGap };

struct HitResult {
    HitZone zone = HitZone::Outside;
    Handle handle = Handle::None;
    Action action = Action::None;
};

inline HitResult hitTestSelector(const Rect& sel, Point p, int hitSize,
                                 const ToolbarLayout& toolbar) {
    if (Action btn = toolbar.hitTest(p); btn != Action::None) {
        return {HitZone::Button, Handle::None, btn};
    }
    if (!toolbar.buttons.empty() && toolbar.bounds.contains(p)) {
        return {HitZone::ToolbarGap, Handle::None, Action::None};
    }
    if (sel.isValid(kMinSize)) {
        if (Handle h = hitTestHandles(sel, p, hitSize); h != Handle::None) {
            return {HitZone::Handle, h, Action::None};
        }
        if (sel.contains(p)) {
            return {HitZone::Inside, Handle::None, Action::None};
        }
    }
    return {HitZone::Outside, Handle::None, Action::None};
}

class SelectorModel {
public:
    void begin(const Rect& virtualBounds, const Options& opts, double dpiScale = 1.0,
               const Rect& initialSelection = {}) {
        bounds_ = virtualBounds;
        options_ = normalized(opts);
        dpiScale_ = std::clamp(dpiScale, 1.0, 4.0);
        confirmedAction_ = Action::None;
        pressedAction_ = Action::None;
        activeHandle_ = Handle::None;
        dragStart_ = {};
        dragAnchorRect_ = {};
        selection_ = {};
        toolbar_ = {};
        hasSelection_ = false;
        state_ = State::Idle;

        if (options_.restoreLastSelection && initialSelection.isValid(kMinSize)) {
            Rect clamped = intersectRect(initialSelection, bounds_);
            if (clamped.isValid(kMinSize)) {
                selection_ = clamped;
                hasSelection_ = true;
                state_ = State::Selected;
                rebuildToolbar();
            }
        }
    }

    State state() const { return state_; }
    const Rect& bounds() const { return bounds_; }
    const Rect& selection() const { return selection_; }
    const Options& options() const { return options_; }
    double dpiScale() const { return dpiScale_; }
    const ToolbarLayout& toolbar() const { return toolbar_; }
    Handle activeHandle() const { return activeHandle_; }
    Action pressedAction() const { return pressedAction_; }
    Action confirmedAction() const { return confirmedAction_; }
    bool hasSelection() const { return hasSelection_ && selection_.isValid(kMinSize); }

    int handleVisualSize() const { return scalePx(options_.handleSize, dpiScale_); }
    int handleHitSize() const { return std::max(scalePx(18, dpiScale_), handleVisualSize() + scalePx(10, dpiScale_)); }

    HitResult hitTest(Point p) const {
        return hitTestSelector(hasSelection_ ? selection_ : Rect{}, p, handleHitSize(), toolbar_);
    }

    bool onPointerDown(Point p) {
        if (state_ == State::Confirming || state_ == State::Cancelled) return false;
        p = clampPoint(p);

        if (state_ == State::Selected) {
            HitResult hit = hitTest(p);
            if (hit.zone == HitZone::Button) {
                state_ = State::ButtonPressed;
                pressedAction_ = hit.action;
                activeHandle_ = Handle::None;
                return true;
            }
            if (hit.zone == HitZone::ToolbarGap) {
                return false;
            }
            if (hit.zone == HitZone::Handle) {
                state_ = State::Resizing;
                activeHandle_ = hit.handle;
                dragStart_ = p;
                dragAnchorRect_ = selection_;
                return true;
            }
            if (hit.zone == HitZone::Inside) {
                state_ = State::Moving;
                activeHandle_ = Handle::None;
                dragStart_ = p;
                dragAnchorRect_ = selection_;
                return true;
            }
        }

        // Clicking outside (or when Idle) begins a new rectangular selection.
        state_ = State::Creating;
        activeHandle_ = Handle::None;
        dragStart_ = p;
        dragAnchorRect_ = {p.x, p.y, p.x, p.y};
        selection_ = dragAnchorRect_;
        hasSelection_ = false;
        toolbar_ = {};
        return true;
    }

    bool onPointerMove(Point p) {
        if (state_ == State::Confirming || state_ == State::Cancelled) return false;
        p = clampPoint(p);

        if (state_ == State::Creating) {
            selection_ = clampRectInside(normalizeRect(dragStart_, p), bounds_);
            return true;
        }
        if (state_ == State::Moving) {
            selection_ = moveRect(dragAnchorRect_, p.x - dragStart_.x, p.y - dragStart_.y, bounds_);
            rebuildToolbar();
            return true;
        }
        if (state_ == State::Resizing) {
            selection_ = resizeRect(dragAnchorRect_, activeHandle_,
                                    p.x - dragStart_.x, p.y - dragStart_.y, bounds_, kMinSize);
            rebuildToolbar();
            return true;
        }
        if (state_ == State::ButtonPressed) {
            return true;
        }
        return false;
    }

    bool onPointerUp(Point p) {
        if (state_ == State::Confirming || state_ == State::Cancelled) return false;
        p = clampPoint(p);

        if (state_ == State::Creating) {
            selection_ = clampRectInside(normalizeRect(dragStart_, p), bounds_);
            if (selection_.isValid(kMinSize)) {
                hasSelection_ = true;
                state_ = State::Selected;
                rebuildToolbar();
            } else {
                selection_ = {};
                hasSelection_ = false;
                state_ = State::Idle;
                toolbar_ = {};
            }
            return true;
        }
        if (state_ == State::ButtonPressed) {
            Action down = pressedAction_;
            pressedAction_ = Action::None;
            Action up = toolbar_.hitTest(p);
            state_ = hasSelection_ && selection_.isValid(kMinSize) ? State::Selected : State::Idle;
            if (up == down && up != Action::None) {
                onActionClick(up);
            }
            return true;
        }
        if (state_ == State::Moving) {
            selection_ = moveRect(dragAnchorRect_, p.x - dragStart_.x, p.y - dragStart_.y, bounds_);
            activeHandle_ = Handle::None;
            state_ = hasSelection_ && selection_.isValid(kMinSize) ? State::Selected : State::Idle;
            rebuildToolbar();
            return true;
        }
        if (state_ == State::Resizing) {
            selection_ = resizeRect(dragAnchorRect_, activeHandle_,
                                    p.x - dragStart_.x, p.y - dragStart_.y, bounds_, kMinSize);
            activeHandle_ = Handle::None;
            state_ = hasSelection_ && selection_.isValid(kMinSize) ? State::Selected : State::Idle;
            rebuildToolbar();
            return true;
        }
        return false;
    }

    void onMouseCaptureLost() {
        if (state_ == State::Creating) {
            if (selection_.isValid(kMinSize)) {
                hasSelection_ = true;
                state_ = State::Selected;
                rebuildToolbar();
            } else {
                selection_ = {};
                hasSelection_ = false;
                state_ = State::Idle;
                toolbar_ = {};
            }
        } else if (state_ == State::Moving || state_ == State::Resizing || state_ == State::ButtonPressed) {
            activeHandle_ = Handle::None;
            pressedAction_ = Action::None;
            state_ = hasSelection_ && selection_.isValid(kMinSize) ? State::Selected : State::Idle;
            rebuildToolbar();
        }
    }

    bool onActionClick(Action action) {
        if (state_ == State::Confirming || state_ == State::Cancelled) return false;
        if (action == Action::Cancel) {
            return requestCancel();
        }
        if (action == Action::Capture || action == Action::CaptureCopy || action == Action::SelectOnly) {
            return requestConfirm(action);
        }
        return false;
    }

    bool requestConfirm(Action action) {
        if (state_ != State::Selected || !hasSelection()) return false;
        if (action != Action::Capture && action != Action::CaptureCopy && action != Action::SelectOnly) {
            return false;
        }
        state_ = State::Confirming;
        confirmedAction_ = action;
        return true;
    }

    bool requestCancel() {
        if (state_ == State::Confirming || state_ == State::Cancelled) return false;
        state_ = State::Cancelled;
        confirmedAction_ = Action::Cancel;
        return true;
    }

    bool onKeyMove(int dx, int dy) {
        if (state_ != State::Selected || !hasSelection()) return false;
        Rect moved = moveRect(selection_, dx, dy, bounds_);
        if (moved == selection_) return false;
        selection_ = moved;
        rebuildToolbar();
        return true;
    }

    bool onKeyResize(int dw, int dh) {
        if (state_ != State::Selected || !hasSelection()) return false;
        Rect next = selection_;
        if (dw != 0) {
            next = resizeRect(next, Handle::MiddleRight, dw, 0, bounds_, kMinSize);
        }
        if (dh != 0) {
            next = resizeRect(next, Handle::BottomCenter, 0, dh, bounds_, kMinSize);
        }
        if (next == selection_) return false;
        selection_ = next;
        rebuildToolbar();
        return true;
    }

    void updateBounds(const Rect& newBounds) {
        bounds_ = newBounds;
        if (hasSelection_) {
            Rect clamped = intersectRect(selection_, bounds_);
            if (clamped.isValid(kMinSize)) {
                selection_ = clamped;
                rebuildToolbar();
            } else {
                selection_ = {};
                hasSelection_ = false;
                state_ = State::Idle;
                toolbar_ = {};
            }
        }
    }

private:
    Point clampPoint(Point p) const {
        if (bounds_.empty()) return p;
        return {std::clamp(p.x, bounds_.left, bounds_.right),
                std::clamp(p.y, bounds_.top, bounds_.bottom)};
    }

    void rebuildToolbar() {
        if (hasSelection_ && selection_.isValid(kMinSize)) {
            toolbar_ = computeToolbarLayout(selection_, bounds_, dpiScale_, options_.showToolbar);
        } else {
            toolbar_ = {};
        }
    }

    State state_ = State::Idle;
    Rect bounds_{};
    Rect selection_{};
    Rect dragAnchorRect_{};
    Point dragStart_{};
    Handle activeHandle_ = Handle::None;
    Action pressedAction_ = Action::None;
    Action confirmedAction_ = Action::None;
    Options options_{};
    double dpiScale_ = 1.0;
    ToolbarLayout toolbar_{};
    bool hasSelection_ = false;
};

struct TerminalResult {
    Action action = Action::Cancel;
    Rect rect{};
    bool confirmed() const {
        return (action == Action::Capture || action == Action::CaptureCopy || action == Action::SelectOnly)
               && rect.isValid(kMinSize);
    }
};

struct CoordinatorHooks {
    std::function<bool()> acquireCapture;      // Should verify ownership after SetCapture (GetCapture() == hwnd)
    std::function<void()> releaseCapture;      // Calls ReleaseCapture() if owned; may synchronously trigger onCaptureChanged(false)
    std::function<bool()> isCaptureOwned;      // Returns true if this window currently owns capture
    std::function<void(const TerminalResult&)> onTerminal; // Called at most once per session
    std::function<void(const std::string&)> onLog;
};

// Production pointer & capture lifecycle coordinator shared by Win32 overlay and regression tests.
// Enforces the v1.3.2 invariant: model_.onPointerUp(pt) ALWAYS runs BEFORE ReleaseCapture().
class PointerEventCoordinator {
public:
    explicit PointerEventCoordinator(SelectorModel& model) : model_(model) {}

    void beginSession(uint64_t sessionId, CoordinatorHooks hooks) {
        sessionId_ = sessionId;
        gestureId_ = 0;
        eventSeq_ = 0;
        releasingIntentionally_ = false;
        cleaningUp_ = false;
        terminalDispatched_ = false;
        hooks_ = std::move(hooks);
    }

    uint64_t sessionId() const { return sessionId_; }
    uint64_t gestureId() const { return gestureId_; }
    uint64_t eventSeq() const { return eventSeq_; }
    bool releasingIntentionally() const { return releasingIntentionally_; }
    bool terminalDispatched() const { return terminalDispatched_; }

    bool onPointerDown(Point pt) {
        if (terminalDispatched_ || cleaningUp_) return false;
        const uint64_t seq = ++eventSeq_;
        const State before = model_.state();
        const HitResult hit = (before == State::Selected) ? model_.hitTest(pt) : HitResult{};
        if (!model_.onPointerDown(pt)) {
            log("seq=" + std::to_string(seq) + " DOWN ignored pt=(" + std::to_string(pt.x) + "," + std::to_string(pt.y) +
                ") zone=" + std::to_string(static_cast<int>(hit.zone)));
            return false;
        }
        ++gestureId_;
        const State after = model_.state();
        bool owned = true;
        if (hooks_.acquireCapture) {
            owned = hooks_.acquireCapture();
        }
        if (!owned) {
            log("seq=" + std::to_string(seq) + " gid=" + std::to_string(gestureId_) +
                " DOWN capture_acquire_failed -> recovering state " + stateName(after));
            model_.onMouseCaptureLost();
            return true;
        }
        log("seq=" + std::to_string(seq) + " gid=" + std::to_string(gestureId_) +
            " DOWN pt=(" + std::to_string(pt.x) + "," + std::to_string(pt.y) +
            ") state " + stateName(before) + "->" + stateName(after) +
            " hitHandle=" + handleName(hit.handle) + " hitBtn=" + actionName(hit.action) +
            " pressed=" + actionName(model_.pressedAction()));
        return true;
    }

    bool onPointerMove(Point pt) {
        if (terminalDispatched_ || cleaningUp_) return false;
        return model_.onPointerMove(pt);
    }

    bool onPointerUp(Point pt) {
        if (terminalDispatched_ || cleaningUp_) return false;
        const uint64_t seq = ++eventSeq_;
        const State before = model_.state();
        const Action pressedBefore = model_.pressedAction();

        // CRITICAL v1.3.2 ORDERING:
        // Always commit the pointer release in the state machine BEFORE releasing mouse capture,
        // because Win32 ReleaseCapture() can synchronously dispatch WM_CAPTURECHANGED.
        const bool handled = model_.onPointerUp(pt);
        const State after = model_.state();
        const TerminalResult result{model_.confirmedAction(), model_.selection()};

        log("seq=" + std::to_string(seq) + " gid=" + std::to_string(gestureId_) +
            " UP pt=(" + std::to_string(pt.x) + "," + std::to_string(pt.y) +
            ") state " + stateName(before) + "->" + stateName(after) +
            " pressedBefore=" + actionName(pressedBefore) +
            " confirmed=" + actionName(result.action));

        if (handled && (after == State::Confirming || after == State::Cancelled)) {
            dispatchTerminalOnce(result);
            return true;
        }

        releaseOwnedCaptureSafely("post_nonterminal_up");
        return handled;
    }

    void onCaptureChanged(bool captureStillOwnedByUs) {
        const uint64_t seq = ++eventSeq_;
        if (captureStillOwnedByUs) return;
        if (releasingIntentionally_ || cleaningUp_ || terminalDispatched_) {
            log("seq=" + std::to_string(seq) + " gid=" + std::to_string(gestureId_) +
                " CAPTURECHANGED ignored (intentional=" + (releasingIntentionally_ ? "1" : "0") +
                " cleanup=" + (cleaningUp_ ? "1" : "0") +
                " terminal=" + (terminalDispatched_ ? "1" : "0") + ")");
            return;
        }
        const State before = model_.state();
        model_.onMouseCaptureLost();
        log("seq=" + std::to_string(seq) + " gid=" + std::to_string(gestureId_) +
            " CAPTURECHANGED external_loss state " + stateName(before) + "->" + stateName(model_.state()));
    }

    void onCancelMode() {
        const uint64_t seq = ++eventSeq_;
        const State before = model_.state();
        model_.onMouseCaptureLost();
        releaseOwnedCaptureSafely("cancel_mode");
        log("seq=" + std::to_string(seq) + " gid=" + std::to_string(gestureId_) +
            " CANCELMODE state " + stateName(before) + "->" + stateName(model_.state()));
    }

    bool onKeyConfirm(Action action) {
        if (terminalDispatched_ || cleaningUp_) return false;
        const uint64_t seq = ++eventSeq_;
        const State before = model_.state();
        if (!model_.requestConfirm(action)) return false;
        const TerminalResult result{model_.confirmedAction(), model_.selection()};
        log("seq=" + std::to_string(seq) + " KEY_CONFIRM " + stateName(before) + "->" +
            stateName(model_.state()) + " action=" + actionName(result.action));
        dispatchTerminalOnce(result);
        return true;
    }

    bool onKeyCancel() {
        if (terminalDispatched_ || cleaningUp_) return false;
        const uint64_t seq = ++eventSeq_;
        const State before = model_.state();
        if (!model_.requestCancel()) return false;
        const TerminalResult result{Action::Cancel, {}};
        log("seq=" + std::to_string(seq) + " KEY_CANCEL " + stateName(before) + "->" +
            stateName(model_.state()));
        dispatchTerminalOnce(result);
        return true;
    }

    void releaseOwnedCaptureSafely(const char* reason) {
        if (!hooks_.isCaptureOwned || !hooks_.isCaptureOwned()) return;
        struct Guard {
            bool& flag;
            explicit Guard(bool& f) : flag(f) { flag = true; }
            ~Guard() { flag = false; }
        };
        Guard guard(releasingIntentionally_);
        log(std::string("releaseOwnedCaptureSafely reason=") + reason);
        if (hooks_.releaseCapture) hooks_.releaseCapture();
    }

    void dispatchTerminalOnce(const TerminalResult& result) {
        if (terminalDispatched_) {
            log("dispatchTerminalOnce suppressed (duplicate)");
            return;
        }
        terminalDispatched_ = true;
        cleaningUp_ = true;
        releaseOwnedCaptureSafely("terminal_cleanup");
        auto cb = std::move(hooks_.onTerminal);
        hooks_.onTerminal = nullptr;
        log(std::string("dispatchTerminalOnce action=") + actionName(result.action));
        if (cb) cb(result);
    }

private:
    void log(const std::string& msg) {
        if (hooks_.onLog) {
            hooks_.onLog("[sid=" + std::to_string(sessionId_) + "] " + msg);
        }
    }

    SelectorModel& model_;
    CoordinatorHooks hooks_{};
    uint64_t sessionId_ = 0;
    uint64_t gestureId_ = 0;
    uint64_t eventSeq_ = 0;
    bool releasingIntentionally_ = false;
    bool cleaningUp_ = false;
    bool terminalDispatched_ = false;
};

} // namespace geo::region
