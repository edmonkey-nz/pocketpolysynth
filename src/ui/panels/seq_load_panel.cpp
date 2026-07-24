#include "ui/panels/seq_load_panel.h"
#include "core/sequencer.h"
#include "ui/render.h"
#include <Arduino.h>

SeqLoadPanel::SeqLoadPanel()
    : _back(ui::PAGE_MARGIN, 54, 110, 36, "< BACK", true),
      _list(ui::PAGE_MARGIN, 100, 660, 290, 40),
      _scrollUp(ui::PAGE_MARGIN + 680, 100, 80, 60, "UP", true),
      _scrollDown(ui::PAGE_MARGIN + 680, 170, 80, 60, "DOWN", true),
      _load(ui::PAGE_MARGIN, 400, 180, 44, "LOAD", true),
      _delete(ui::PAGE_MARGIN + 200, 400, 180, 44, "DELETE", true) {
}

void SeqLoadPanel::init() {
    addWidget(&_back);
    addWidget(&_list);
    addWidget(&_scrollUp);
    addWidget(&_scrollDown);
    addWidget(&_load);
    addWidget(&_delete);

    _back.onPress(onBackPress, this);
    _list.onSelect(onSelect, this);
    _scrollUp.onPress(onScrollUpPress, this);
    _scrollDown.onPress(onScrollDownPress, this);
    _load.onPress(onLoadPress, this);
    _delete.onPress(onDeletePress, this);

    refreshList();
}

void SeqLoadPanel::drawChrome() {
}

void SeqLoadPanel::refreshList() {
    uint8_t n = seq_store::count();
    for (uint8_t i = 0; i < n; i++) _nameRefs[i] = seq_store::nameAt(i);
    _list.setItems(_nameRefs, n);
}

void SeqLoadPanel::doLoad() {
    const char* name = _list.selectedName();
    if (!name) {
        Serial.println("[seq] load: no pattern selected");
        return;
    }
    if (sequencer::loadPattern(name)) {
        Serial.printf("[seq] loaded '%s'\n", name);
        // A load is "done" the moment it succeeds — return to the grid so
        // the result is immediately visible, same as tapping BACK.
        if (_backCb) _backCb(_backCtx);
    } else {
        Serial.printf("[seq] load failed: '%s'\n", name);
    }
}

void SeqLoadPanel::doDelete() {
    const char* name = _list.selectedName();
    if (!name) {
        Serial.println("[seq] delete: no pattern selected");
        return;
    }
    if (seq_store::remove(name)) {
        Serial.printf("[seq] deleted '%s'\n", name);
        refreshList();
    } else {
        Serial.printf("[seq] delete failed: '%s'\n", name);
    }
}

void SeqLoadPanel::onSelect(int8_t, void*) {
    // Selector already redraws its own highlight — nothing else needed.
}

void SeqLoadPanel::onLoadPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    static_cast<SeqLoadPanel*>(ctx)->doLoad();
}

void SeqLoadPanel::onDeletePress(const char* label, bool down, void* ctx) {
    if (!down) return;
    static_cast<SeqLoadPanel*>(ctx)->doDelete();
}

void SeqLoadPanel::onScrollUpPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    static_cast<SeqLoadPanel*>(ctx)->_list.scrollBy(-1);
}

void SeqLoadPanel::onScrollDownPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    static_cast<SeqLoadPanel*>(ctx)->_list.scrollBy(1);
}

void SeqLoadPanel::onBackPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    auto* self = static_cast<SeqLoadPanel*>(ctx);
    if (self->_backCb) self->_backCb(self->_backCtx);
}
