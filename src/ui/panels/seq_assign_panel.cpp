#include "ui/panels/seq_assign_panel.h"
#include "core/sequencer.h"
#include "ui/render.h"
#include <string.h>
#include <stdio.h>

namespace {
constexpr int16_t ROW_Y = 110;
constexpr int16_t ROW_H = 40;
constexpr int16_t ROW_GAP = 6;
constexpr int16_t ROW_W = 760; // full content width minus PAGE_MARGIN both sides

int16_t rowY(uint8_t i) { return ROW_Y + i * (ROW_H + ROW_GAP); }
} // namespace

SeqAssignPanel::SeqAssignPanel()
    : _back(ui::PAGE_MARGIN, 54, 110, 36, "< BACK", true),
      _row{
          Button(ui::PAGE_MARGIN, rowY(0), ROW_W, ROW_H, "1", true),
          Button(ui::PAGE_MARGIN, rowY(1), ROW_W, ROW_H, "2", true),
          Button(ui::PAGE_MARGIN, rowY(2), ROW_W, ROW_H, "3", true),
          Button(ui::PAGE_MARGIN, rowY(3), ROW_W, ROW_H, "4", true),
          Button(ui::PAGE_MARGIN, rowY(4), ROW_W, ROW_H, "5", true),
          Button(ui::PAGE_MARGIN, rowY(5), ROW_W, ROW_H, "6", true),
          Button(ui::PAGE_MARGIN, rowY(6), ROW_W, ROW_H, "7", true),
          Button(ui::PAGE_MARGIN, rowY(7), ROW_W, ROW_H, "8", true),
      } {
}

void SeqAssignPanel::init() {
    addWidget(&_back);
    _back.onPress(onBackPress, this);

    for (uint8_t i = 0; i < seq_store::NUM_TRACKS; i++) {
        addWidget(&_row[i]);
        _ctx[i] = { this, i };
        _row[i].onPress(onRowPress, &_ctx[i]);
        refreshRow(i);
    }

    _picker.init();
    _picker.onBack(onPickerBack, this);
    _picker.onPick(onPickerPick, this);
}

void SeqAssignPanel::drawChrome() {
}

void SeqAssignPanel::refreshRow(uint8_t track) {
    snprintf(_rowLabel[track], sizeof(_rowLabel[track]), "%d: %s",
             track + 1, sequencer::trackPatchName(track));
    _row[track].setLabel(_rowLabel[track]);
}

void SeqAssignPanel::applyPending() {
    Pending p = _pending;
    _pending = Pending::NONE;

    if (p == Pending::OPEN) {
        _pickingTrack = _pendingTrack;
        _pickerOpen = true;
        ui::clearContentArea();
        _picker.refreshList(); // patch_store may have changed since last open
        _picker.drawChrome();
        _picker.render(true);
    } else if (p == Pending::CLOSE) {
        _pickerOpen = false;
        refreshRow(_pickingTrack); // reflect whatever was picked (or wasn't)
        ui::clearContentArea();
        Panel::render(true);
    }
}

void SeqAssignPanel::tick() {
    if (_pending != Pending::NONE) {
        applyPending();
        return;
    }
    // PatchPickerPanel has no tick() logic of its own — nothing to delegate.
}

void SeqAssignPanel::render(bool full) {
    if (_pickerOpen) {
        _picker.render(full);
        return;
    }
    Panel::render(full);
}

void SeqAssignPanel::onTouch(int16_t x, int16_t y, bool justPressed, bool justReleased) {
    if (_pickerOpen) {
        _picker.onTouch(x, y, justPressed, justReleased);
        return;
    }
    Panel::onTouch(x, y, justPressed, justReleased);
}

void SeqAssignPanel::onRelease() {
    if (_pickerOpen) {
        _picker.onRelease();
        return;
    }
    Panel::onRelease();
}

void SeqAssignPanel::onBackPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    auto* self = static_cast<SeqAssignPanel*>(ctx);
    if (self->_backCb) self->_backCb(self->_backCtx);
}

void SeqAssignPanel::onRowPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    auto* tctx = static_cast<TrackCtx*>(ctx);
    tctx->panel->requestOpenPicker(tctx->track);
}

void SeqAssignPanel::onPickerBack(void* ctx) {
    static_cast<SeqAssignPanel*>(ctx)->requestClosePicker();
}

void SeqAssignPanel::onPickerPick(const char* name, void* ctx) {
    auto* self = static_cast<SeqAssignPanel*>(ctx);
    sequencer::setTrackPatch(self->_pickingTrack, name);
    self->requestClosePicker();
}
