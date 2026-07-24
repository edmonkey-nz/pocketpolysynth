#pragma once
#include "ui/widgets/widget.h"

// Single-select vertical list of text rows — e.g. the patch names in the
// SD browser, or the param list in the MIDI-map panel. Shows as many rows
// as fit in its bounds; scrollBy() shifts which rows are visible (pair it
// with a couple of small up/down Buttons in the owning panel — see
// PatchPanel/MidiMapPanel for the pattern).
class Selector : public Widget {
public:
    Selector(int16_t x, int16_t y, int16_t w, int16_t h, int16_t rowH);

    // `names` pointers must stay valid for as long as they're set — the
    // Selector only stores the pointers, not copies.
    void setItems(const char* const* names, uint8_t count);
    int8_t selectedIndex() const { return _selected; }
    const char* selectedName() const;
    void onSelect(void (*cb)(int8_t index, void* ctx), void* ctx) { _cb = cb; _ctx = ctx; }

    void scrollBy(int8_t rows);

    void onTouchDown(int16_t px, int16_t py) override;

protected:
    void draw() override;

private:
    static constexpr uint8_t MAX_ITEMS = 48;
    const char* _items[MAX_ITEMS] = {};
    uint8_t _itemCount = 0;
    int8_t _selected = -1;
    int16_t _rowH;
    int16_t _scrollOffset = 0;
    void (*_cb)(int8_t, void*) = nullptr;
    void* _ctx = nullptr;
};
