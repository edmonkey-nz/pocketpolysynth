#include "ui/panels/midimap_panel.h"
#include "midi/midi_map.h"
#include "ui/render.h"
#include <string.h>
#include <stdio.h>

MidiMapPanel::MidiMapPanel()
    : _back      (ui::PAGE_MARGIN, 54, 110, 36, "< BACK", true),
      _list      (ui::PAGE_MARGIN, 100, 640, 290, 33),
      _scrollUp  (ui::PAGE_MARGIN + 660, 100, 100, 60, "UP", true),
      _scrollDown(ui::PAGE_MARGIN + 660, 170, 100, 60, "DOWN", true),
      _learn     (ui::PAGE_MARGIN, 400, 220, 44, "LEARN", true),
      _clear     (ui::PAGE_MARGIN + 240, 400, 220, 44, "CLEAR", true) {
}

void MidiMapPanel::init() {
    addWidget(&_back);
    addWidget(&_list);
    addWidget(&_scrollUp);
    addWidget(&_scrollDown);
    addWidget(&_learn);
    addWidget(&_clear);

    _back.onPress(onBackPress, this);
    _list.onSelect(onSelect, this);
    _scrollUp.onPress(onScrollUpPress, this);
    _scrollDown.onPress(onScrollDownPress, this);
    _learn.onPress(onLearnPress, this);
    _clear.onPress(onClearPress, this);

    refreshList();
}

void MidiMapPanel::drawChrome() {
}

void MidiMapPanel::tick() {
    bool learning = midi_map::isLearning();
    if (_wasLearning && !learning) {
        _learn.setLabel("LEARN");
        refreshList();
    }
    _wasLearning = learning;
}

void MidiMapPanel::onRelease() {
    Panel::onRelease();
    // Covers leaving via a direct top-level tab switch (bypassing the
    // in-panel BACK button) — either way, don't leave a stale learn
    // waiting in the background for a page that's no longer visible.
    cancelLearnIfActive();
}

void MidiMapPanel::cancelLearnIfActive() {
    if (!midi_map::isLearning()) return;
    midi_map::cancelLearn();
    _learn.setLabel("LEARN");
}

void MidiMapPanel::refreshList() {
    uint8_t n = param_registry::count();
    for (uint8_t i = 0; i < n; i++) {
        const char* id = param_registry::idAt(i);
        int16_t foundCC = -1;
        for (uint8_t b = 0; b < midi_map::count(); b++) {
            if (strcmp(midi_map::paramIdAt(b), id) == 0) {
                foundCC = midi_map::ccAt(b);
                break;
            }
        }
        if (foundCC >= 0) {
            snprintf(_rowLabels[i], sizeof(_rowLabels[i]), "%s (CC %d)", id, foundCC);
        } else {
            snprintf(_rowLabels[i], sizeof(_rowLabels[i]), "%s", id);
        }
        _rowRefs[i] = _rowLabels[i];
    }
    _list.setItems(_rowRefs, n);
}

void MidiMapPanel::doLearn() {
    // Toggle: tap again while listening cancels, rather than restarting.
    if (midi_map::isLearning()) {
        cancelLearnIfActive();
        return;
    }
    int8_t idx = _list.selectedIndex();
    if (idx < 0) return;
    midi_map::startLearn(param_registry::idAt(idx));
    _learn.setLabel("LISTENING...");
}

void MidiMapPanel::doClear() {
    int8_t idx = _list.selectedIndex();
    if (idx < 0) return;
    const char* id = param_registry::idAt(idx);
    for (uint8_t b = 0; b < midi_map::count(); b++) {
        if (strcmp(midi_map::paramIdAt(b), id) == 0) {
            midi_map::unbind(midi_map::ccAt(b));
            break;
        }
    }
    refreshList();
}

void MidiMapPanel::onSelect(int8_t, void*) {
    // Selector already redraws its own highlight — nothing else needed.
}

void MidiMapPanel::onLearnPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    static_cast<MidiMapPanel*>(ctx)->doLearn();
}

void MidiMapPanel::onClearPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    static_cast<MidiMapPanel*>(ctx)->doClear();
}

void MidiMapPanel::onScrollUpPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    static_cast<MidiMapPanel*>(ctx)->_list.scrollBy(-1);
}

void MidiMapPanel::onScrollDownPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    static_cast<MidiMapPanel*>(ctx)->_list.scrollBy(1);
}

void MidiMapPanel::onBackPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    auto* self = static_cast<MidiMapPanel*>(ctx);
    self->cancelLearnIfActive();
    if (self->_backCb) self->_backCb(self->_backCtx);
}
