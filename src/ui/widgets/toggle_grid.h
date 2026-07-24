#pragma once
#include "ui/widgets/widget.h"

// Draws one option's glyph into the given cell rect (background/selection
// fill is already drawn by ToggleGrid itself — this only draws the
// icon/glyph on top). `selected` lets the glyph invert for contrast.
using IconDrawFn = void (*)(int16_t x, int16_t y, int16_t w, int16_t h, bool selected);

// Single-select row of small buttons, each its own tap target — e.g. a
// waveform picker (SAW/PULSE/TRI/SINE) or filter-type picker (OFF/LPF/
// BPF/HPF/LPF24). Replaces a single "tap to cycle" Button when there are
// few enough options to just show all of them at once. Each option can
// render as an icon (waveform shape, filter curve) or plain text.
class ToggleGrid : public Widget {
public:
    // Lays out `count` cells in a single row starting at (x,y), `gap` px
    // apart. Pass icons OR labels (whichever isn't used, pass nullptr).
    ToggleGrid(int16_t x, int16_t y, int16_t cellW, int16_t cellH, int16_t gap,
               uint8_t count, const IconDrawFn* icons, const char* const* labels);

    uint8_t selectedIndex() const { return _selected; }
    void setSelectedIndex(uint8_t idx); // also fires onChange, like a real tap would
    void onChange(void (*cb)(uint8_t index, void* ctx), void* ctx) { _cb = cb; _ctx = ctx; }
    void registerParam(const char* id); // exposes selection as 0..count-1

    void onTouchDown(int16_t px, int16_t py) override;

protected:
    void draw() override;

private:
    int16_t _cellW, _cellH, _gap;
    uint8_t _count;
    const IconDrawFn* _icons;
    const char* const* _labels;
    uint8_t _selected = 0;
    void (*_cb)(uint8_t, void*) = nullptr;
    void* _ctx = nullptr;
};
