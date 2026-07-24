#pragma once
#include "ui/panel.h"
#include "ui/widgets/selector.h"
#include "ui/widgets/button.h"
#include "storage/seq_store.h"

// Sequence browse/load/delete sub-view, hosted inside SeqPanel the same
// way SeqAssignPanel is — a real list instead of a blind "cycle to next
// saved pattern" button (that v1 shortcut wasn't distinguishable from
// doing nothing when two patterns happened to look alike). Mirrors
// PatchPanel's proven list/LOAD/DELETE layout exactly, just for sequences.
class SeqLoadPanel : public Panel {
public:
    SeqLoadPanel();

    void init() override;
    void drawChrome() override;

    // Call before showing this view — patterns saved since it was last
    // built (or since the last time it was open) wouldn't otherwise
    // appear; the list is a snapshot, not live-bound to seq_store.
    void refreshList();

    void onBack(void (*cb)(void* ctx), void* ctx) { _backCb = cb; _backCtx = ctx; }

private:
    void doLoad();
    void doDelete();

    static void onSelect(int8_t index, void* ctx);
    static void onLoadPress(const char* label, bool down, void* ctx);
    static void onDeletePress(const char* label, bool down, void* ctx);
    static void onScrollUpPress(const char* label, bool down, void* ctx);
    static void onScrollDownPress(const char* label, bool down, void* ctx);
    static void onBackPress(const char* label, bool down, void* ctx);

    Button _back;
    Selector _list;
    Button _scrollUp;
    Button _scrollDown;
    Button _load;
    Button _delete;
    const char* _nameRefs[seq_store::MAX_PATTERNS];

    void (*_backCb)(void*) = nullptr;
    void* _backCtx = nullptr;
};
