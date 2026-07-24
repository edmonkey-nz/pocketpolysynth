#include "ui/panels/settings_panel.h"
#include "ui/render.h"
#include "core/ui_settings.h"
#include "audio/serial_audio_stream.h"
#include "midi/serial_midi.h"
#include <Arduino.h>

// Diagnostic: skip the indicator's actual lcd draw calls (state tracking
// still runs) — isolates whether a DISPLAY REDRAW happening at the same
// moment as amy_engine::noteOn() is what crashes the board (a sharper
// theory than "touch" — this indicator's redraw is driven by MIDI-in,
// not touch, and reproduced the same crash class). Set to 0 once
// confirmed either way.
#define DIAGNOSTIC_SKIP_MIDI_INDICATOR_DRAW 1

namespace {
constexpr uint32_t MIDI_INDICATOR_HOLD_MS = 300;
}

SettingsPanel::SettingsPanel()
    : _menu(ui::PAGE_MARGIN, 54, 400, 280, 44),
      _open(ui::PAGE_MARGIN, 350, 180, 44, "OPEN", true),
      _showPercent(ui::PAGE_MARGIN + 200, 350, 220, 44, "SHOW %", false),
      _midiDebugLog(ui::PAGE_MARGIN, 404, 220, 44, "MIDI DEBUG LOG", false),
      _audioStream(ui::PAGE_MARGIN + 240, 404, 220, 44, "AUDIO STREAM", false),
      _testTone(ui::PAGE_MARGIN + 480, 404, 220, 44, "TEST TONE", true) {
    _sections[0] = &_midiMap;
}

void SettingsPanel::init() {
    addWidget(&_menu);
    addWidget(&_open);
    addWidget(&_showPercent);
    addWidget(&_midiDebugLog);
    addWidget(&_audioStream);
    addWidget(&_testTone);

    _menu.onSelect(onSelect, this);
    _open.onPress(onOpenPress, this);
    _showPercent.onPress(onShowPercentPress, this);
    _midiDebugLog.onPress(onMidiDebugLogPress, this);
    _audioStream.onPress(onAudioStreamPress, this);
    _testTone.onPress(onTestTonePress, this);
    _menu.setItems(_sectionNames, NUM_SECTIONS);
    _showPercent.setValue(ui_settings::showKnobPercent());
    _midiDebugLog.setValue(ui_settings::midiDebugLog());
    _audioStream.setValue(ui_settings::audioStreamEnabled());

    for (uint8_t i = 0; i < NUM_SECTIONS; i++) _sections[i]->init();
    _midiMap.onBack(onSectionBack, this);
}

void SettingsPanel::drawChrome() {
    drawMidiIndicator();
}

void SettingsPanel::drawMidiIndicator() {
    uint32_t last = serial_midi::lastActivityMs();
    bool active = last != 0 && (millis() - last) < MIDI_INDICATOR_HOLD_MS;

#if !DIAGNOSTIC_SKIP_MIDI_INDICATOR_DRAW
    constexpr int16_t x = ui::PAGE_MARGIN;
    constexpr int16_t y = 458;
    constexpr int16_t w = 300;
    constexpr int16_t h = 20;
    lcd.fillRect(x, y, w, h, ui::COLOR_BG);
    lcd.setFont(&fonts::FreeSans9pt7b);
    lcd.setTextDatum(lgfx::top_left);
    lcd.setTextColor(active ? ui::COLOR_ACCENT : ui::COLOR_DIM, ui::COLOR_BG);
    lcd.drawString(active ? "MIDI: receiving" : "MIDI: --", x, y);
#endif
    _midiIndicatorLit = active;
}

void SettingsPanel::openSection(int8_t idx) {
    if (idx < 0 || idx >= NUM_SECTIONS) return;
    _activeSection = idx;
    _sectionNeedsFullRedraw = true;
}

void SettingsPanel::closeSection() {
    _activeSection = -1;
    ui::clearContentArea();
    Panel::render(true); // redraw the menu/OPEN/SHOW % fresh
}

void SettingsPanel::render(bool full) {
    if (_activeSection < 0) {
        Panel::render(full);
        return;
    }

    Panel* section = _sections[_activeSection];
    if (full || _sectionNeedsFullRedraw) {
        ui::clearContentArea();
        section->drawChrome();
        section->render(true);
        _sectionNeedsFullRedraw = false;
    } else {
        section->render(false);
    }
}

void SettingsPanel::onTouch(int16_t x, int16_t y, bool justPressed, bool justReleased) {
    if (_activeSection < 0) {
        Panel::onTouch(x, y, justPressed, justReleased);
        return;
    }
    _sections[_activeSection]->onTouch(x, y, justPressed, justReleased);
}

void SettingsPanel::onRelease() {
    if (_activeSection < 0) {
        Panel::onRelease();
        return;
    }
    _sections[_activeSection]->onRelease();
}

void SettingsPanel::tick() {
    if (_activeSection < 0) {
        uint32_t last = serial_midi::lastActivityMs();
        bool active = last != 0 && (millis() - last) < MIDI_INDICATOR_HOLD_MS;
        if (active != _midiIndicatorLit) drawMidiIndicator();
    }
    if (_activeSection >= 0) _sections[_activeSection]->tick();
}

void SettingsPanel::onSelect(int8_t, void*) {
    // Selector already redraws its own highlight — nothing else needed.
}

void SettingsPanel::onOpenPress(const char* label, bool down, void* ctx) {
    if (!down) return;
    auto* self = static_cast<SettingsPanel*>(ctx);
    self->openSection(self->_menu.selectedIndex());
}

void SettingsPanel::onShowPercentPress(const char* label, bool on, void* ctx) {
    ui_settings::setShowKnobPercent(on);
}

void SettingsPanel::onMidiDebugLogPress(const char* label, bool on, void* ctx) {
    ui_settings::setMidiDebugLog(on);
}

void SettingsPanel::onAudioStreamPress(const char* label, bool on, void* ctx) {
    ui_settings::setAudioStreamEnabled(on);
}

void SettingsPanel::onTestTonePress(const char* label, bool down, void* ctx) {
    if (!down) return;
    serial_audio_stream::triggerTestTone();
}

void SettingsPanel::onSectionBack(void* ctx) {
    static_cast<SettingsPanel*>(ctx)->closeSection();
}
