#include "ui/panels/seq_panel.h"
#include "core/sequencer.h"
#include "ui/keyboard.h"
#include "ui/render.h"
#include <Arduino.h>
#include <string.h>

namespace {
constexpr int16_t TRANSPORT_Y = 46;
constexpr int16_t MUTE_W = 36;
constexpr int16_t NOTE_W = 54;
constexpr int16_t LEFT_INNER_GAP = 4;
constexpr int16_t GRID_GAP = 6;
constexpr int16_t GRID_X = ui::PAGE_MARGIN + MUTE_W + LEFT_INNER_GAP + NOTE_W + GRID_GAP; // 120
constexpr int16_t GRID_Y = 139;
constexpr int16_t CELL_W = 38;
constexpr int16_t CELL_H = 40;
constexpr int16_t CELL_GAP = 3;

int16_t rowY(uint8_t i) { return GRID_Y + i * (CELL_H + CELL_GAP); }

// note 60 = C4 (middle C convention) — matches what most MIDI keyboards
// label their keys, so a learned note reads back recognizably.
void noteName(uint8_t note, char* buf, size_t bufSize) {
    static const char* NAMES[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    int octave = note / 12 - 1;
    snprintf(buf, bufSize, "%s%d", NAMES[note % 12], octave);
}
} // namespace

SeqPanel::SeqPanel()
    : _playStop(ui::PAGE_MARGIN, TRANSPORT_Y, 80, 44, "PLAY", false),
      _bpm(ui::PAGE_MARGIN + 90, TRANSPORT_Y, 44, "BPM", 40.0f, 300.0f, 120.0f),
      _save(ui::PAGE_MARGIN + 164, TRANSPORT_Y, 70, 44, "SAVE", true),
      _saveAs(ui::PAGE_MARGIN + 244, TRANSPORT_Y, 90, 44, "SAVE AS", true),
      _load(ui::PAGE_MARGIN + 344, TRANSPORT_Y, 70, 44, "LOAD", true),
      _patch(ui::PAGE_MARGIN + 424, TRANSPORT_Y, 70, 44, "PATCH", true),
      _mute{
          Button(ui::PAGE_MARGIN, rowY(0), MUTE_W, CELL_H, "1", false),
          Button(ui::PAGE_MARGIN, rowY(1), MUTE_W, CELL_H, "2", false),
          Button(ui::PAGE_MARGIN, rowY(2), MUTE_W, CELL_H, "3", false),
          Button(ui::PAGE_MARGIN, rowY(3), MUTE_W, CELL_H, "4", false),
          Button(ui::PAGE_MARGIN, rowY(4), MUTE_W, CELL_H, "5", false),
          Button(ui::PAGE_MARGIN, rowY(5), MUTE_W, CELL_H, "6", false),
          Button(ui::PAGE_MARGIN, rowY(6), MUTE_W, CELL_H, "7", false),
          Button(ui::PAGE_MARGIN, rowY(7), MUTE_W, CELL_H, "8", false),
      },
      _noteLearn{
          Button(ui::PAGE_MARGIN + MUTE_W + LEFT_INNER_GAP, rowY(0), NOTE_W, CELL_H, "C4", true),
          Button(ui::PAGE_MARGIN + MUTE_W + LEFT_INNER_GAP, rowY(1), NOTE_W, CELL_H, "C4", true),
          Button(ui::PAGE_MARGIN + MUTE_W + LEFT_INNER_GAP, rowY(2), NOTE_W, CELL_H, "C4", true),
          Button(ui::PAGE_MARGIN + MUTE_W + LEFT_INNER_GAP, rowY(3), NOTE_W, CELL_H, "C4", true),
          Button(ui::PAGE_MARGIN + MUTE_W + LEFT_INNER_GAP, rowY(4), NOTE_W, CELL_H, "C4", true),
          Button(ui::PAGE_MARGIN + MUTE_W + LEFT_INNER_GAP, rowY(5), NOTE_W, CELL_H, "C4", true),
          Button(ui::PAGE_MARGIN + MUTE_W + LEFT_INNER_GAP, rowY(6), NOTE_W, CELL_H, "C4", true),
          Button(ui::PAGE_MARGIN + MUTE_W + LEFT_INNER_GAP, rowY(7), NOTE_W, CELL_H, "C4", true),
      },
      _grid(GRID_X, GRID_Y, CELL_W, CELL_H, CELL_GAP, seq_store::NUM_TRACKS, seq_store::NUM_STEPS) {
}

void SeqPanel::init() {
    addWidget(&_playStop);
    addWidget(&_bpm);
    addWidget(&_save);
    addWidget(&_saveAs);
    addWidget(&_load);
    addWidget(&_patch);
    for (uint8_t i = 0; i < seq_store::NUM_TRACKS; i++) addWidget(&_mute[i]);
    for (uint8_t i = 0; i < seq_store::NUM_TRACKS; i++) addWidget(&_noteLearn[i]);
    addWidget(&_grid);

    _bpm.showValueLabel(" BPM");

    _playStop.onPress(onPlayStopPress, this);
    _bpm.onChange(onBpmChange, this);
    _save.onPress(onSavePress, this);
    _saveAs.onPress(onSaveAsPress, this);
    _load.onPress(onLoadPress, this);
    _patch.onPress(onAssignPress, this);
    for (uint8_t i = 0; i < seq_store::NUM_TRACKS; i++) {
        _mute[i].onPress(onMutePress, this);
        _noteLearnCtx[i] = { this, i };
        _noteLearn[i].onPress(onNoteLearnPress, &_noteLearnCtx[i]);
        refreshNoteLabel(i);
    }
    _grid.bind(gridIsActive, gridIsMuted, gridToggle, this);

    _assign.init();
    _assign.onBack(onAssignBack, this);
    _loadView.init();
    _loadView.onBack(onLoadBack, this);

    sequencer::setBpm(_bpm.value());
}

void SeqPanel::drawChrome() {
    drawPatternName();
}

void SeqPanel::drawPatternName() {
    // Small readout so SAVE/LOAD are visibly confirmable — otherwise a
    // successful load of a pattern with identical content to the current
    // one (e.g. two still-blank patterns) looks like "nothing happened".
    constexpr int16_t x = ui::PAGE_MARGIN + 514;
    constexpr int16_t w = 800 - ui::PAGE_MARGIN - x;
    lcd.fillRect(x, TRANSPORT_Y, w, 44, ui::COLOR_BG);
    lcd.setFont(&fonts::FreeSans9pt7b);
    lcd.setTextDatum(lgfx::middle_left);
    lcd.setTextColor(ui::COLOR_DIM, ui::COLOR_BG);
    lcd.drawString(sequencer::patternName(), x, TRANSPORT_Y + 22);
    strncpy(_lastDrawnPatternName, sequencer::patternName(), sizeof(_lastDrawnPatternName) - 1);
    _lastDrawnPatternName[sizeof(_lastDrawnPatternName) - 1] = '\0';
}

void SeqPanel::applyPendingSubView() {
    _hasPendingSubView = false;
    switch (_pendingSubView) {
        case SubView::ASSIGN: openAssignNow(); return;
        case SubView::LOAD: openLoadNow(); return;
        case SubView::NONE: closeSubViewNow(); return;
    }
}

void SeqPanel::openAssignNow() {
    _subView = SubView::ASSIGN;
    ui::clearContentArea();
    _assign.drawChrome();
    _assign.render(true);
}

void SeqPanel::openLoadNow() {
    _subView = SubView::LOAD;
    ui::clearContentArea();
    _loadView.refreshList(); // patterns saved since this view was last open otherwise wouldn't show
    _loadView.drawChrome();
    _loadView.render(true);
}

void SeqPanel::closeSubViewNow() {
    _subView = SubView::NONE;

    // A LOAD may have changed BPM/mutes/notes/steps out from under the
    // transport widgets — resync them BEFORE the full redraw below so it
    // paints current values, not stale ones.
    _bpm.setValue(sequencer::bpm());
    for (uint8_t i = 0; i < seq_store::NUM_TRACKS; i++) {
        _mute[i].setValue(sequencer::isMuted(i));
        refreshNoteLabel(i);
    }
    _grid.markDirty();

    ui::clearContentArea();
    Panel::render(true); // redraw the normal transport/grid view fresh
    drawPatternName();   // not a widget, so Panel::render() above doesn't cover it
}

void SeqPanel::render(bool full) {
    switch (_subView) {
        case SubView::ASSIGN: _assign.render(full); return;
        case SubView::LOAD: _loadView.render(full); return;
        default: Panel::render(full); return;
    }
}

void SeqPanel::onTouch(int16_t x, int16_t y, bool justPressed, bool justReleased) {
    switch (_subView) {
        case SubView::ASSIGN: _assign.onTouch(x, y, justPressed, justReleased); return;
        case SubView::LOAD: _loadView.onTouch(x, y, justPressed, justReleased); return;
        default: Panel::onTouch(x, y, justPressed, justReleased); return;
    }
}

void SeqPanel::onRelease() {
    switch (_subView) {
        case SubView::ASSIGN: _assign.onRelease(); return;
        case SubView::LOAD: _loadView.onRelease(); return;
        default: Panel::onRelease(); return;
    }
}

void SeqPanel::refreshNoteLabel(uint8_t track) {
    char buf[8];
    noteName(sequencer::defaultNote(track), buf, sizeof(buf));
    _noteLearn[track].setLabel(buf);
}

void SeqPanel::tick() {
    if (_hasPendingSubView) {
        applyPendingSubView();
        return; // the view just changed underneath — resume normal tick() next frame
    }

    switch (_subView) {
        case SubView::ASSIGN: _assign.tick(); return; // lets its own nested picker apply pending transitions
        case SubView::LOAD: _loadView.tick(); return;
        default: break;
    }

    int8_t ph = sequencer::isPlaying() ? sequencer::currentStep() : -1;
    if (ph != _lastPlayhead) {
        _lastPlayhead = ph;
        _grid.setPlayhead(ph);
    }

    bool playing = sequencer::isPlaying();
    if (playing != _playStop.value()) {
        // Sequencer stopped/started from outside a direct button press
        // (not currently possible, but keeps the label honest if that
        // ever changes) — resync without re-firing the press callback.
        _playStop.setLabel(playing ? "STOP" : "PLAY");
    }

    bool learning = sequencer::isLearningNote();
    if (_wasLearningNote && !learning) {
        // A learn just completed (or was cancelled) somewhere — refresh
        // every label since we don't track which track it was here.
        for (uint8_t i = 0; i < seq_store::NUM_TRACKS; i++) refreshNoteLabel(i);
    }
    _wasLearningNote = learning;

    // Guarded to the normal view: this coordinate region belongs to the
    // transport row, which isn't on screen while a sub-view is open —
    // drawing here then would corrupt that view instead.
    if (_subView == SubView::NONE && strcmp(sequencer::patternName(), _lastDrawnPatternName) != 0) {
        drawPatternName();
    }
}

void SeqPanel::onPlayStopPress(const char* label, bool on, void* ctx) {
    auto* self = static_cast<SeqPanel*>(ctx);
    if (on) {
        sequencer::play();
        self->_playStop.setLabel("STOP");
    } else {
        sequencer::stop();
        self->_playStop.setLabel("PLAY");
    }
}

void SeqPanel::onBpmChange(const char* label, float v, void* ctx) {
    sequencer::setBpm(v);
}

void SeqPanel::onSavePress(const char* label, bool down, void* ctx) {
    if (!down) return;
    // Overwrites the currently loaded/named pattern directly — no naming
    // prompt. SAVE AS below is what prompts for a name.
    const char* name = sequencer::patternName();
    if (sequencer::savePattern(name)) {
        Serial.printf("[seq] saved '%s'\n", name);
    } else {
        Serial.printf("[seq] save failed: '%s'\n", name);
    }
}

void SeqPanel::onSaveAsPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    auto* self = static_cast<SeqPanel*>(ctx);
    keyboard::open(sequencer::patternName(), onSaveNameEntered, self);
}

void SeqPanel::onLoadPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    static_cast<SeqPanel*>(ctx)->requestSubView(SubView::LOAD);
}

void SeqPanel::onSaveNameEntered(const char* text, bool accepted, void* ctx) {
    if (!accepted || text[0] == '\0') {
        Serial.println("[seq] save cancelled");
        return;
    }
    if (sequencer::savePattern(text)) {
        Serial.printf("[seq] saved '%s'\n", text);
    } else {
        Serial.printf("[seq] save failed: '%s'\n", text);
    }
}

void SeqPanel::onMutePress(const char* label, bool on, void* ctx) {
    // Each mute button is labeled with its own track number ("1".."8"),
    // so that doubles as the track index — no separate per-button context
    // needed. `on` is the button's own new toggled state, so this must be
    // an absolute set, not sequencer::toggleMute() — a real tap already
    // flips `on` itself; calling toggleMute() here too would double-flip.
    // (setMuted() is also what lets closeSubView() resync this button
    // after a LOAD without corrupting the mute state it's syncing FROM.)
    uint8_t track = (uint8_t)(label[0] - '1');
    sequencer::setMuted(track, on);
}

void SeqPanel::onNoteLearnPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    auto* tctx = static_cast<TrackCtx*>(ctx);
    SeqPanel* self = tctx->panel;
    uint8_t track = tctx->track;

    // Toggle: tap again while listening on this same track cancels,
    // mirroring midi_map's LEARN/LISTENING behavior.
    if (sequencer::isLearningNote() && sequencer::learningTrack() == track) {
        sequencer::cancelNoteLearn();
        self->refreshNoteLabel(track);
        return;
    }
    sequencer::armNoteLearn(track);
    self->_noteLearn[track].setLabel("...");
}

void SeqPanel::onAssignPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    static_cast<SeqPanel*>(ctx)->requestSubView(SubView::ASSIGN);
}

void SeqPanel::onAssignBack(void* ctx) {
    static_cast<SeqPanel*>(ctx)->requestSubView(SubView::NONE);
}

void SeqPanel::onLoadBack(void* ctx) {
    static_cast<SeqPanel*>(ctx)->requestSubView(SubView::NONE);
}

bool SeqPanel::gridIsActive(uint8_t track, uint8_t step, void* ctx) {
    return sequencer::isStepActive(track, step);
}

bool SeqPanel::gridIsMuted(uint8_t track, void* ctx) {
    return sequencer::isMuted(track);
}

void SeqPanel::gridToggle(uint8_t track, uint8_t step, void* ctx) {
    sequencer::toggleStep(track, step);
}
