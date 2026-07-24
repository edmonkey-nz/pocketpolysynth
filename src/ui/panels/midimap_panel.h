#pragma once
#include "ui/panel.h"
#include "ui/widgets/selector.h"
#include "ui/widgets/button.h"
#include "core/param_registry.h"

// MIDI-learn / CC-mapping UI (CLAUDE.md §8, §9): pick a parameter from the
// list, tap LEARN, then move a CC on the connected MIDI device to bind
// it — the row updates automatically once bound. CLEAR removes the
// selected param's binding. Bindings persist via midi/midi_map (a system
// setting, not part of any patch).
//
// Hosted as a section inside SettingsPanel — onBack() lets the host know
// when to return to its own menu (the BACK button here, not a tab).
class MidiMapPanel : public Panel {
public:
    MidiMapPanel();

    void init() override;
    void drawChrome() override;
    void tick() override;
    void onRelease() override; // also cancels an in-progress learn — see .cpp

    void onBack(void (*cb)(void* ctx), void* ctx) { _backCb = cb; _backCtx = ctx; }

private:
    void refreshList();
    void doLearn();
    void doClear();
    void cancelLearnIfActive();

    static void onSelect(int8_t index, void* ctx);
    static void onLearnPress(const char* label, bool down, void* ctx);
    static void onClearPress(const char* label, bool down, void* ctx);
    static void onScrollUpPress(const char* label, bool down, void* ctx);
    static void onScrollDownPress(const char* label, bool down, void* ctx);
    static void onBackPress(const char* label, bool down, void* ctx);

    Button _back;
    Selector _list;
    Button _scrollUp;
    Button _scrollDown;
    Button _learn;
    Button _clear;
    char _rowLabels[param_registry::MAX_PARAMS][32];
    const char* _rowRefs[param_registry::MAX_PARAMS];
    bool _wasLearning = false;
    void (*_backCb)(void*) = nullptr;
    void* _backCtx = nullptr;
};
