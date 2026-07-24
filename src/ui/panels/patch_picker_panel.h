#pragma once
#include "ui/panel.h"
#include "ui/widgets/selector.h"
#include "ui/widgets/button.h"
#include "storage/patch_store.h"

// Generic "pick a saved patch" browse screen — a real list instead of the
// original blind "tap a row to cycle to the next patch" v1 shortcut.
// Hosted inside SeqAssignPanel exactly the way SeqLoadPanel/SeqAssignPanel
// are hosted inside SeqPanel (nesting the same container-delegate pattern
// one level deeper).
class PatchPickerPanel : public Panel {
public:
    PatchPickerPanel();

    void init() override;
    void drawChrome() override;
    void refreshList(); // call before opening, in case patches changed since

    void onBack(void (*cb)(void* ctx), void* ctx) { _backCb = cb; _backCtx = ctx; }
    // Fired when the user confirms a pick — NOT on mere row selection.
    void onPick(void (*cb)(const char* name, void* ctx), void* ctx) { _pickCb = cb; _pickCtx = ctx; }

private:
    static void onSelect(int8_t index, void* ctx);
    static void onUsePress(const char* label, bool down, void* ctx);
    static void onScrollUpPress(const char* label, bool down, void* ctx);
    static void onScrollDownPress(const char* label, bool down, void* ctx);
    static void onBackPress(const char* label, bool down, void* ctx);

    Button _back;
    Selector _list;
    Button _scrollUp;
    Button _scrollDown;
    Button _use;
    const char* _nameRefs[patch_store::MAX_PATCHES];

    void (*_backCb)(void*) = nullptr;
    void* _backCtx = nullptr;
    void (*_pickCb)(const char*, void*) = nullptr;
    void* _pickCtx = nullptr;
};
