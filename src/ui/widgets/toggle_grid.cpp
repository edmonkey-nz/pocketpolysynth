#include "ui/widgets/toggle_grid.h"
#include "ui/render.h"
#include "core/param_registry.h"

ToggleGrid::ToggleGrid(int16_t x, int16_t y, int16_t cellW, int16_t cellH, int16_t gap,
                       uint8_t count, const IconDrawFn* icons, const char* const* labels)
    : Widget(x, y, count * cellW + (count - 1) * gap, cellH),
      _cellW(cellW), _cellH(cellH), _gap(gap), _count(count), _icons(icons), _labels(labels) {
}

void ToggleGrid::setSelectedIndex(uint8_t idx) {
    if (idx >= _count || idx == _selected) return;
    _selected = idx;
    markDirty();
    if (_cb) _cb(_selected, _ctx);
}

void ToggleGrid::onTouchDown(int16_t px, int16_t py) {
    int16_t rel = px - boundsX;
    if (rel < 0) return;
    int16_t stride = _cellW + _gap;
    uint8_t idx = rel / stride;
    if (idx >= _count) return;
    if (rel - idx * stride >= _cellW) return; // tapped in the gap between cells
    setSelectedIndex(idx);
}

void ToggleGrid::draw() {
    for (uint8_t i = 0; i < _count; i++) {
        int16_t cx = boundsX + i * (_cellW + _gap);
        bool sel = (i == _selected);

        lcd.fillRoundRect(cx, boundsY, _cellW, _cellH, 6,
                           sel ? ui::COLOR_ACCENT : ui::COLOR_SURFACE);
        lcd.fillRoundRect(cx + 2, boundsY + 2, _cellW - 4, _cellH - 4, 4,
                           sel ? ui::COLOR_ACCENT : ui::COLOR_BG);

        if (_icons && _icons[i]) {
            _icons[i](cx, boundsY, _cellW, _cellH, sel);
        } else if (_labels && _labels[i]) {
            lcd.setFont(&fonts::FreeSans9pt7b);
            lcd.setTextDatum(lgfx::middle_center);
            lcd.setTextColor(sel ? ui::COLOR_BG : ui::COLOR_FG, sel ? ui::COLOR_ACCENT : ui::COLOR_BG);
            lcd.drawString(_labels[i], cx + _cellW / 2, boundsY + _cellH / 2);
        }
    }
}

void ToggleGrid::registerParam(const char* id) {
    param_registry::add(
        id, 0.0f, (float)(_count - 1),
        [](void* ctx) { return (float)static_cast<ToggleGrid*>(ctx)->_selected; },
        [](float v, void* ctx) {
            static_cast<ToggleGrid*>(ctx)->setSelectedIndex((uint8_t)(v + 0.5f));
        },
        this);
}
