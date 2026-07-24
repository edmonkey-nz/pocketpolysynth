#include "ui/widgets/selector.h"
#include "ui/render.h"

Selector::Selector(int16_t x, int16_t y, int16_t w, int16_t h, int16_t rowH)
    : Widget(x, y, w, h), _rowH(rowH) {
}

void Selector::setItems(const char* const* names, uint8_t count) {
    if (count > MAX_ITEMS) count = MAX_ITEMS;
    for (uint8_t i = 0; i < count; i++) _items[i] = names[i];
    _itemCount = count;
    if (_selected >= (int8_t)_itemCount) _selected = -1;
    if (_scrollOffset > (int16_t)_itemCount - 1) _scrollOffset = 0;
    if (_scrollOffset < 0) _scrollOffset = 0;
    markDirty();
}

const char* Selector::selectedName() const {
    return (_selected >= 0 && _selected < (int8_t)_itemCount) ? _items[_selected] : nullptr;
}

void Selector::scrollBy(int8_t rows) {
    uint8_t maxVisible = boundsH / _rowH;
    int16_t maxOffset = (int16_t)_itemCount - maxVisible;
    if (maxOffset < 0) maxOffset = 0;

    int16_t newOffset = _scrollOffset + rows;
    if (newOffset < 0) newOffset = 0;
    if (newOffset > maxOffset) newOffset = maxOffset;
    if (newOffset == _scrollOffset) return;

    _scrollOffset = newOffset;
    markDirty();
}

void Selector::onTouchDown(int16_t px, int16_t py) {
    int16_t row = (py - boundsY) / _rowH;
    if (row < 0) return;
    int16_t itemIdx = _scrollOffset + row;
    if (itemIdx >= _itemCount) return;
    _selected = (int8_t)itemIdx;
    markDirty();
    if (_cb) _cb(_selected, _ctx);
}

void Selector::draw() {
    // Clear the whole list region every redraw — CLAUDE.md §7: selection
    // lists must fully repaint so exactly one row can be highlighted (no
    // additive highlight bug).
    lcd.fillRect(boundsX, boundsY, boundsW, boundsH, ui::COLOR_BG);

    uint8_t maxVisible = boundsH / _rowH;
    uint8_t visible = _itemCount - _scrollOffset;
    if (visible > maxVisible) visible = maxVisible;

    lcd.setFont(&fonts::FreeSans9pt7b);
    lcd.setTextDatum(lgfx::middle_left);

    for (uint8_t i = 0; i < visible; i++) {
        int16_t itemIdx = _scrollOffset + i;
        int16_t rowY = boundsY + i * _rowH;
        bool sel = (itemIdx == _selected);
        int bg = sel ? ui::COLOR_SURFACE : ui::COLOR_BG;
        lcd.fillRect(boundsX, rowY, boundsW, _rowH - 2, bg);
        lcd.setTextColor(sel ? ui::COLOR_FG : ui::COLOR_DIM, bg);
        lcd.drawString(_items[itemIdx], boundsX + 12, rowY + (_rowH - 2) / 2);
    }
}
