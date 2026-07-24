#include "ui/panels/patch_picker_panel.h"
#include "ui/render.h"
#include <Arduino.h>

PatchPickerPanel::PatchPickerPanel()
    : _back(ui::PAGE_MARGIN, 54, 110, 36, "< BACK", true),
      _list(ui::PAGE_MARGIN, 100, 660, 290, 40),
      _scrollUp(ui::PAGE_MARGIN + 680, 100, 80, 60, "UP", true),
      _scrollDown(ui::PAGE_MARGIN + 680, 170, 80, 60, "DOWN", true),
      _use(ui::PAGE_MARGIN, 400, 300, 44, "USE THIS PATCH", true) {
}

void PatchPickerPanel::init() {
    addWidget(&_back);
    addWidget(&_list);
    addWidget(&_scrollUp);
    addWidget(&_scrollDown);
    addWidget(&_use);

    _back.onPress(onBackPress, this);
    _list.onSelect(onSelect, this);
    _scrollUp.onPress(onScrollUpPress, this);
    _scrollDown.onPress(onScrollDownPress, this);
    _use.onPress(onUsePress, this);

    refreshList();
}

void PatchPickerPanel::drawChrome() {
}

void PatchPickerPanel::refreshList() {
    uint8_t n = patch_store::count();
    for (uint8_t i = 0; i < n; i++) _nameRefs[i] = patch_store::nameAt(i);
    _list.setItems(_nameRefs, n);
}

void PatchPickerPanel::onSelect(int8_t, void*) {
    // Selector already redraws its own highlight — nothing else needed.
}

void PatchPickerPanel::onUsePress(const char* label, bool down, void* ctx) {
    if (!down) return;
    auto* self = static_cast<PatchPickerPanel*>(ctx);
    const char* name = self->_list.selectedName();
    if (!name) {
        Serial.println("[patch-picker] no patch selected");
        return;
    }
    if (self->_pickCb) self->_pickCb(name, self->_pickCtx);
}

void PatchPickerPanel::onScrollUpPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    static_cast<PatchPickerPanel*>(ctx)->_list.scrollBy(-1);
}

void PatchPickerPanel::onScrollDownPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    static_cast<PatchPickerPanel*>(ctx)->_list.scrollBy(1);
}

void PatchPickerPanel::onBackPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    auto* self = static_cast<PatchPickerPanel*>(ctx);
    if (self->_backCb) self->_backCb(self->_backCtx);
}
