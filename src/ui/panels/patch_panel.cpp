#include "ui/panels/patch_panel.h"
#include "ui/keyboard.h"
#include "ui/render.h"
#include <Arduino.h>

PatchPanel::PatchPanel()
    : _list(ui::PAGE_MARGIN, 70, 660, 300, 40),
      _scrollUp(ui::PAGE_MARGIN + 680, 70, 80, 60, "UP", true),
      _scrollDown(ui::PAGE_MARGIN + 680, 140, 80, 60, "DOWN", true),
      _load(ui::PAGE_MARGIN, 400, 180, 44, "LOAD", true),
      _saveAs(ui::PAGE_MARGIN + 200, 400, 180, 44, "SAVE AS", true),
      _delete(ui::PAGE_MARGIN + 400, 400, 180, 44, "DELETE", true) {
}

void PatchPanel::init() {
    addWidget(&_list);
    addWidget(&_scrollUp);
    addWidget(&_scrollDown);
    addWidget(&_load);
    addWidget(&_saveAs);
    addWidget(&_delete);

    _list.onSelect(onSelect, this);
    _scrollUp.onPress(onScrollUpPress, this);
    _scrollDown.onPress(onScrollDownPress, this);
    _load.onPress(onLoadPress, this);
    _saveAs.onPress(onSaveAsPress, this);
    _delete.onPress(onDeletePress, this);

    refreshList();
}

void PatchPanel::drawChrome() {
}

void PatchPanel::refreshList() {
    uint8_t n = patch_store::count();
    for (uint8_t i = 0; i < n; i++) _nameRefs[i] = patch_store::nameAt(i);
    _list.setItems(_nameRefs, n);
}

void PatchPanel::doLoad() {
    const char* name = _list.selectedName();
    if (!name) {
        Serial.println("[patch] load: no patch selected");
        return;
    }
    if (patch_store::load(name)) {
        Serial.printf("[patch] loaded '%s'\n", name);
    } else {
        Serial.printf("[patch] load failed: '%s'\n", name);
    }
}

void PatchPanel::doSave(const char* name) {
    if (patch_store::save(name)) {
        Serial.printf("[patch] saved '%s'\n", name);
        refreshList();
    } else {
        Serial.printf("[patch] save failed: '%s'\n", name);
    }
}

void PatchPanel::doDelete() {
    const char* name = _list.selectedName();
    if (!name) {
        Serial.println("[patch] delete: no patch selected");
        return;
    }
    if (patch_store::remove(name)) {
        Serial.printf("[patch] deleted '%s'\n", name);
        refreshList();
    } else {
        Serial.printf("[patch] delete failed: '%s'\n", name);
    }
}

void PatchPanel::onSelect(int8_t, void*) {
    // Selector already redraws its own highlight — nothing else needed.
}

void PatchPanel::onLoadPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    static_cast<PatchPanel*>(ctx)->doLoad();
}

void PatchPanel::onSaveAsPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    auto* self = static_cast<PatchPanel*>(ctx);
    const char* current = self->_list.selectedName();
    keyboard::open(current ? current : "", onSaveNameEntered, self);
}

void PatchPanel::onDeletePress(const char* label, bool down, void* ctx) {
    if (!down) return;
    static_cast<PatchPanel*>(ctx)->doDelete();
}

void PatchPanel::onScrollUpPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    static_cast<PatchPanel*>(ctx)->_list.scrollBy(-1);
}

void PatchPanel::onScrollDownPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    static_cast<PatchPanel*>(ctx)->_list.scrollBy(1);
}

void PatchPanel::onSaveNameEntered(const char* text, bool accepted, void* ctx) {
    auto* self = static_cast<PatchPanel*>(ctx);
    if (!accepted || text[0] == '\0') {
        Serial.println("[patch] save cancelled");
        return;
    }
    self->doSave(text);
}
