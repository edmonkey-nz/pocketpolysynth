#pragma once
#include "ui/panel.h"
#include "ui/widgets/button.h"
#include "ui/panels/patch_picker_panel.h"
#include "storage/seq_store.h"

// "Which patch plays which sequencer row" sub-view, hosted inside SeqPanel
// exactly the way SettingsPanel hosts MidiMapPanel (Panel::render/onTouch/
// onRelease are virtual for this). One wide button per track; tapping it
// opens PatchPickerPanel (a real browse list) as a further nested
// sub-view — same container-delegate pattern one level deeper.
//
// Opening/closing that nested picker is deferred to tick() rather than
// done synchronously inside a button's press callback — see SeqPanel.h's
// requestSubView() comment for why: switching which Panel owns dispatch
// mid-gesture breaks the touch-up half of that same gesture.
class SeqAssignPanel : public Panel {
public:
    SeqAssignPanel();

    void init() override;
    void drawChrome() override;
    void tick() override;
    void render(bool full) override;
    void onTouch(int16_t x, int16_t y, bool justPressed, bool justReleased) override;
    void onRelease() override;

    void onBack(void (*cb)(void* ctx), void* ctx) { _backCb = cb; _backCtx = ctx; }

private:
    enum class Pending { NONE, OPEN, CLOSE };

    void refreshRow(uint8_t track);
    void requestOpenPicker(uint8_t track) { _pending = Pending::OPEN; _pendingTrack = track; }
    void requestClosePicker() { _pending = Pending::CLOSE; }
    void applyPending();

    static void onBackPress(const char* label, bool down, void* ctx);
    static void onRowPress(const char* label, bool down, void* ctx);
    static void onPickerBack(void* ctx);
    static void onPickerPick(const char* name, void* ctx);

    Button _back;
    Button _row[seq_store::NUM_TRACKS];
    char _rowLabel[seq_store::NUM_TRACKS][40];

    struct TrackCtx { SeqAssignPanel* panel; uint8_t track; };
    TrackCtx _ctx[seq_store::NUM_TRACKS];

    PatchPickerPanel _picker;
    bool _pickerOpen = false;
    uint8_t _pickingTrack = 0;
    Pending _pending = Pending::NONE;
    uint8_t _pendingTrack = 0;

    void (*_backCb)(void*) = nullptr;
    void* _backCtx = nullptr;
};
