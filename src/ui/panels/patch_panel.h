#pragma once
#include "ui/panel.h"
#include "ui/widgets/selector.h"
#include "ui/widgets/button.h"
#include "storage/patch_store.h"

// SD patch browser (CLAUDE.md §5 ui/panels/patch_panel.h): list, load,
// save-as (via the keyboard modal), and delete patches. Values round-trip
// through param_registry, so this panel never needs to know what "TUNE"
// or "CUTOFF" actually mean.
class PatchPanel : public Panel {
public:
    PatchPanel();

    void init() override;
    void drawChrome() override;

private:
    void refreshList();
    void doLoad();
    void doSave(const char* name);
    void doDelete();

    static void onSelect(int8_t index, void* ctx);
    static void onLoadPress(const char* label, bool down, void* ctx);
    static void onSaveAsPress(const char* label, bool down, void* ctx);
    static void onDeletePress(const char* label, bool down, void* ctx);
    static void onSaveNameEntered(const char* text, bool accepted, void* ctx);
    static void onScrollUpPress(const char* label, bool down, void* ctx);
    static void onScrollDownPress(const char* label, bool down, void* ctx);

    Selector _list;
    Button _scrollUp;
    Button _scrollDown;
    Button _load;
    Button _saveAs;
    Button _delete;
    const char* _nameRefs[patch_store::MAX_PATCHES];
};
