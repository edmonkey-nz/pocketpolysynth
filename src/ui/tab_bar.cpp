#include "ui/tab_bar.h"
#include "ui/render.h"
#include <string.h>

void TabBar::addTab(const char* name, Panel* panel) {
    if (_count >= MAX_TABS) return;
    strncpy(_names[_count], name, sizeof(_names[_count]) - 1);
    _panels[_count] = panel;
    panel->init();
    _count++;
}

void TabBar::begin() {
    if (_count == 0) return;
    redrawActive();
}

void TabBar::redrawActive() {
    ui::clearContentArea();
    drawBar();
    _panels[_active]->drawChrome();
    _panels[_active]->render(true);
}

void TabBar::forceRedraw() {
    if (_count == 0) return;
    redrawActive();
}

void TabBar::drawBar() {
    if (_count == 0) return;
    int16_t tabW = SCREEN_W / _count;
    lcd.setFont(&fonts::FreeSans9pt7b);
    lcd.setTextDatum(lgfx::middle_center);
    for (uint8_t i = 0; i < _count; i++) {
        int16_t tx = i * tabW;
        bool active = (i == _active);
        int bg = active ? ui::COLOR_SURFACE : ui::COLOR_BG;
        lcd.fillRect(tx, 0, tabW, ui::TAB_BAR_H, bg);
        lcd.setTextColor(active ? ui::COLOR_FG : ui::COLOR_DIM, bg);
        lcd.drawString(_names[i], tx + tabW / 2, ui::TAB_BAR_H / 2);
        if (active) {
            lcd.fillRect(tx, ui::TAB_BAR_H - 3, tabW, 3, ui::COLOR_ACCENT);
        }
    }
}

void TabBar::selectTab(uint8_t index) {
    if (index >= _count || index == _active) return;
    _panels[_active]->onRelease(); // §7: release outgoing panel's active widget
    _active = index;
    redrawActive();
}

void TabBar::onTouch(int16_t x, int16_t y, bool justPressed, bool justReleased) {
    if (justPressed) {
        _gestureInBar = (y < ui::TAB_BAR_H);
        if (_gestureInBar) {
            int16_t tabW = SCREEN_W / _count;
            uint8_t idx = x / tabW;
            if (idx < _count) selectTab(idx);
            return;
        }
    }

    if (_gestureInBar) {
        if (justReleased) _gestureInBar = false;
        return;
    }

    _panels[_active]->onTouch(x, y, justPressed, justReleased);
}

void TabBar::update() {
    _panels[_active]->tick();
    _panels[_active]->render(false);
}
