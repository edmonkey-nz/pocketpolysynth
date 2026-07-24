#pragma once
#include <stdint.h>

// Callback types shared by value-bearing widgets (Knob, Slider -> float;
// Button -> bool). label lets one callback function serve several widgets.
using ValueChangeCB = void (*)(const char* label, float value, void* ctx);
using PressCB       = void (*)(const char* label, bool value, void* ctx);

// Base for every touchable, redrawable control (CLAUDE.md §5 ui/widgets,
// §7 redraw discipline). Each widget owns its bounds, a dirty flag, and
// its value; it repaints only its own bounds, never the whole screen.
class Widget {
public:
    Widget(int16_t x, int16_t y, int16_t w, int16_t h)
        : boundsX(x), boundsY(y), boundsW(w), boundsH(h) {}
    virtual ~Widget() = default;

    // Repaints if dirty, or unconditionally when full is true (used on
    // tab switch / initial panel draw, per §7).
    void render(bool full) {
        if (dirty || full) {
            draw();
            dirty = false;
        }
    }

    virtual bool hitTest(int16_t px, int16_t py) const {
        return px >= boundsX && px < boundsX + boundsW &&
               py >= boundsY && py < boundsY + boundsH;
    }

    virtual void onTouchDown(int16_t px, int16_t py) {}
    virtual void onTouchMove(int16_t px, int16_t py) {}
    virtual void onTouchUp() {}

    void markDirty() { dirty = true; }

protected:
    virtual void draw() = 0;

    int16_t boundsX, boundsY, boundsW, boundsH;

private:
    bool dirty = true;
};
