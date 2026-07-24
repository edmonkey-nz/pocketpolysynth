#include "ui/panel.h"

void Panel::addWidget(Widget* w) {
    if (_widgetCount < MAX_WIDGETS) _widgets[_widgetCount++] = w;
}

void Panel::render(bool full) {
    for (uint8_t i = 0; i < _widgetCount; i++) _widgets[i]->render(full);
}

void Panel::onTouch(int16_t x, int16_t y, bool justPressed, bool justReleased) {
    if (justPressed) {
        _active = nullptr;
        for (uint8_t i = 0; i < _widgetCount; i++) {
            if (_widgets[i]->hitTest(x, y)) {
                _active = _widgets[i];
                _active->onTouchDown(x, y);
                break;
            }
        }
    } else if (_active) {
        _active->onTouchMove(x, y);
    }

    if (justReleased && _active) {
        _active->onTouchUp();
        _active = nullptr;
    }
}

void Panel::onRelease() {
    if (_active) {
        _active->onTouchUp();
        _active = nullptr;
    }
}
