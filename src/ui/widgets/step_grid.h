#pragma once
#include "ui/widgets/widget.h"

// The whole sequencer step grid as ONE widget — 8 tracks x 16 steps would
// be 128 Widget instances if built as individual Buttons, blowing past
// Panel::MAX_WIDGETS. Matches ToggleGrid's pattern (one widget owns a
// row of tap targets) extended to two dimensions.
//
// Doesn't own step state itself — asks the caller (via bind()) whether
// each cell is active/muted, so it stays in sync with core/sequencer's
// own pattern data without duplicating it.
class StepGrid : public Widget {
public:
    using IsActiveFn = bool (*)(uint8_t track, uint8_t step, void* ctx);
    using IsMutedFn  = bool (*)(uint8_t track, void* ctx);
    using ToggleFn   = void (*)(uint8_t track, uint8_t step, void* ctx);

    StepGrid(int16_t x, int16_t y, int16_t cellW, int16_t cellH, int16_t gap,
              uint8_t numTracks, uint8_t numSteps);

    void bind(IsActiveFn isActive, IsMutedFn isMuted, ToggleFn onToggle, void* ctx);

    // -1 = no playhead shown. Redraws the whole grid (like any other
    // change here) rather than tracking old/new column separately —
    // matches the project's existing "simple over clever" redraw calls.
    void setPlayhead(int8_t step);

    void onTouchDown(int16_t px, int16_t py) override;

protected:
    void draw() override;

private:
    int16_t _cellW, _cellH, _gap;
    uint8_t _numTracks, _numSteps;
    IsActiveFn _isActive = nullptr;
    IsMutedFn _isMuted = nullptr;
    ToggleFn _onToggle = nullptr;
    void* _ctx = nullptr;
    int8_t _playhead = -1;
};
