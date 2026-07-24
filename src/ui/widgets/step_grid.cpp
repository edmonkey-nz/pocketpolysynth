#include "ui/widgets/step_grid.h"
#include "ui/render.h"

StepGrid::StepGrid(int16_t x, int16_t y, int16_t cellW, int16_t cellH, int16_t gap,
                     uint8_t numTracks, uint8_t numSteps)
    : Widget(x, y, numSteps * cellW + (numSteps - 1) * gap,
              numTracks * cellH + (numTracks - 1) * gap),
      _cellW(cellW), _cellH(cellH), _gap(gap), _numTracks(numTracks), _numSteps(numSteps) {
}

void StepGrid::bind(IsActiveFn isActive, IsMutedFn isMuted, ToggleFn onToggle, void* ctx) {
    _isActive = isActive;
    _isMuted = isMuted;
    _onToggle = onToggle;
    _ctx = ctx;
}

void StepGrid::setPlayhead(int8_t step) {
    if (step == _playhead) return;
    _playhead = step;
    markDirty();
}

void StepGrid::onTouchDown(int16_t px, int16_t py) {
    int16_t relX = px - boundsX;
    int16_t relY = py - boundsY;
    if (relX < 0 || relY < 0) return;

    int16_t strideX = _cellW + _gap;
    int16_t strideY = _cellH + _gap;
    uint8_t step = relX / strideX;
    uint8_t track = relY / strideY;
    if (step >= _numSteps || track >= _numTracks) return;
    if (relX - step * strideX >= _cellW) return; // tapped the gap
    if (relY - track * strideY >= _cellH) return;

    if (_onToggle) _onToggle(track, step, _ctx);
    markDirty();
}

void StepGrid::draw() {
    for (uint8_t t = 0; t < _numTracks; t++) {
        bool muted = _isMuted ? _isMuted(t, _ctx) : false;
        int16_t cy = boundsY + t * (_cellH + _gap);

        for (uint8_t s = 0; s < _numSteps; s++) {
            bool active = _isActive ? _isActive(t, s, _ctx) : false;
            bool ph = (s == _playhead);
            int16_t cx = boundsX + s * (_cellW + _gap);

            int color;
            if (ph) {
                color = active ? (muted ? ui::COLOR_DIM : TFT_WHITE) : ui::COLOR_BORDER;
            } else {
                color = active ? (muted ? ui::COLOR_DIM : ui::COLOR_ACCENT) : ui::COLOR_SURFACE;
            }

            lcd.fillRoundRect(cx, cy, _cellW, _cellH, 3, color);
        }
    }
}
