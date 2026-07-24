#pragma once
#include "ui/widgets/widget.h"

// Base for one tab's content (CLAUDE.md §5, §7). Touch capture is generic
// here so panels never write per-control touch-routing code: on press,
// hit-test finds the ONE widget that captures the gesture; every
// subsequent move goes only to that widget until release. That is what
// keeps a drag from bleeding onto a neighbouring control.
class Panel {
public:
    virtual ~Panel() = default;

    virtual void init() {}           // build/add widgets once
    virtual void drawChrome() {}     // panel-specific static decoration
    virtual void syncFromParams() {} // no-op unless a panel needs to react to external param changes
    virtual void tick() {}           // called every loop tick while this panel is active, regardless of touch

    // Virtual so a container panel (e.g. SettingsPanel) can delegate these
    // to whichever hosted sub-panel is currently open, instead of using
    // its own widget list — the default bodies (panel.cpp) are what every
    // ordinary tab uses.
    virtual void render(bool full);
    virtual void onTouch(int16_t x, int16_t y, bool justPressed, bool justReleased);
    virtual void onRelease(); // §7: always called on gesture end, even off-widget

protected:
    // Sized to fit the keyboard modal's key grid (26 letter/symbol keys +
    // 5 control keys), the widest consumer of this base class.
    static constexpr uint8_t MAX_WIDGETS = 36;
    void addWidget(Widget* w);

    Widget* _widgets[MAX_WIDGETS] = {};
    uint8_t _widgetCount = 0;
    Widget* _active = nullptr;
};
