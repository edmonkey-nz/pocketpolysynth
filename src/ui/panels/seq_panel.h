#pragma once
#include "ui/panel.h"
#include "ui/widgets/button.h"
#include "ui/widgets/knob.h"
#include "ui/widgets/step_grid.h"
#include "ui/panels/seq_assign_panel.h"
#include "ui/panels/seq_load_panel.h"
#include "storage/seq_store.h"

// Step sequencer tab (CLAUDE.md §5 ui/panels/seq_panel.h, future.md
// "Sequencer data model", milestone 11). Compact single-screen layout:
// a transport row (play/stop, bpm, save/load, patch-assign) plus the full
// 8x16 grid below it, using the whole content area.
//
// SAVE overwrites the current pattern name directly; SAVE AS opens the
// keyboard modal (like PatchPanel) to save under a new name. LOAD and
// PATCH each open a full-screen hosted sub-view — same container-delegate
// pattern as SettingsPanel hosting MidiMapPanel (Panel::render/onTouch/
// onRelease are virtual for exactly this) — rather than cramming a
// pattern browser or a per-row patch picker into the already-tight grid.
class SeqPanel : public Panel {
public:
    SeqPanel();

    void init() override;
    void drawChrome() override;
    void tick() override; // syncs playhead + transport button label from sequencer state
    void render(bool full) override;
    void onTouch(int16_t x, int16_t y, bool justPressed, bool justReleased) override;
    void onRelease() override;

private:
    enum class SubView { NONE, ASSIGN, LOAD };

    // Switching _subView must NEVER happen synchronously inside a touch
    // callback: a momentary button's press fires mid-onTouch(), and
    // swapping which Panel owns dispatch right then leaves the matching
    // touch-UP half of the SAME gesture routed to whichever view is
    // active by the time it arrives — which, since the switch already
    // happened, is the wrong one (its own _active was never set this
    // gesture). Callbacks just set _pendingSubView; tick() applies it at
    // the start of the next frame, a safe point between gestures.
    void requestSubView(SubView v) { _pendingSubView = v; _hasPendingSubView = true; }
    void applyPendingSubView();
    void openAssignNow();
    void openLoadNow();
    void closeSubViewNow(); // returns to the normal transport/grid view, resyncing widgets

    static void onAssignBack(void* ctx);
    static void onLoadBack(void* ctx);
    static void onPlayStopPress(const char* label, bool on, void* ctx);
    static void onBpmChange(const char* label, float v, void* ctx);
    static void onSavePress(const char* label, bool down, void* ctx);   // overwrites the current pattern name
    static void onSaveAsPress(const char* label, bool down, void* ctx); // prompts for a (new) name
    static void onLoadPress(const char* label, bool down, void* ctx);
    static void onSaveNameEntered(const char* text, bool accepted, void* ctx);
    static void onMutePress(const char* label, bool on, void* ctx);
    static void onNoteLearnPress(const char* label, bool down, void* ctx);
    static void onAssignPress(const char* label, bool down, void* ctx);

    static bool gridIsActive(uint8_t track, uint8_t step, void* ctx);
    static bool gridIsMuted(uint8_t track, void* ctx);
    static void gridToggle(uint8_t track, uint8_t step, void* ctx);

    void refreshNoteLabel(uint8_t track);
    void drawPatternName(); // small text readout so SAVE/LOAD are visibly confirmable

    Button _playStop;
    Knob _bpm;
    Button _save;
    Button _saveAs;
    Button _load;
    Button _patch;
    SeqAssignPanel _assign;
    SeqLoadPanel _loadView;
    SubView _subView = SubView::NONE;
    SubView _pendingSubView = SubView::NONE;
    bool _hasPendingSubView = false;
    Button _mute[seq_store::NUM_TRACKS];
    // Shows each track's default note (e.g. "C4"); tap arms MIDI-learn for
    // that track, mirroring midi_map's CC-learn LEARN/LISTENING toggle.
    Button _noteLearn[seq_store::NUM_TRACKS];
    StepGrid _grid;

    // Note-learn buttons' labels change to show the note name, so (unlike
    // the mute buttons) the label can't double as the track index — each
    // button gets its own {panel, track} context instead.
    struct TrackCtx { SeqPanel* panel; uint8_t track; };
    TrackCtx _noteLearnCtx[seq_store::NUM_TRACKS];

    int8_t _lastPlayhead = -2;  // forces one initial sync
    bool _wasLearningNote = false;
    char _lastDrawnPatternName[32] = "\x01"; // sentinel that can't match a real name — forces the first draw
};
