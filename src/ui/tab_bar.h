#pragma once
#include "ui/panel.h"

// Tab strip across the top of the screen. Owns which Panel is active and
// enforces "full clear only on tab switch, never per frame" (CLAUDE.md
// §7): switching tabs clears the content area once and force-redraws the
// new panel; every other tick only flushes dirty widgets.
class TabBar {
public:
    static constexpr uint8_t MAX_TABS = 8;

    void addTab(const char* name, Panel* panel);
    void begin(); // call once after all tabs added
    void onTouch(int16_t x, int16_t y, bool justPressed, bool justReleased);
    void update(); // call every loop tick
    // Full repaint of the active tab — call after something else (e.g. a
    // modal) has drawn over the whole screen and given control back.
    void forceRedraw();

private:
    void drawBar();
    void redrawActive(); // shared by begin()/selectTab()/forceRedraw()
    void selectTab(uint8_t index);

    char _names[MAX_TABS][16] = {};
    Panel* _panels[MAX_TABS] = {};
    uint8_t _count = 0;
    uint8_t _active = 0;
    bool _gestureInBar = false;
};
