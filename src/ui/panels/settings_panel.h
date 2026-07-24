#pragma once
#include "ui/panel.h"
#include "ui/widgets/selector.h"
#include "ui/widgets/button.h"
#include "ui/panels/midimap_panel.h"

// Settings tab: a menu of system-level setting sections plus a couple of
// direct toggles (SHOW %) that don't need a whole sub-page. MIDI MAPPING
// is the only section today; adding another later (audio config, display
// brightness, etc.) is: add its Panel as a member, add it to _sections[]
// and _sectionNames[], bump NUM_SECTIONS — the menu/delegation machinery
// below doesn't change. Delegates render/touch/tick to whichever section
// is open (Panel::render/onTouch/onRelease are virtual for exactly this).
class SettingsPanel : public Panel {
public:
    SettingsPanel();

    void init() override;
    void drawChrome() override;
    void tick() override;
    void render(bool full) override;
    void onTouch(int16_t x, int16_t y, bool justPressed, bool justReleased) override;
    void onRelease() override;

private:
    static constexpr uint8_t NUM_SECTIONS = 1;

    void openSection(int8_t idx);
    void closeSection();
    void drawMidiIndicator(); // "MIDI: receiving" flash — see serial_midi::lastActivityMs()

    static void onSelect(int8_t index, void* ctx);
    static void onOpenPress(const char* label, bool down, void* ctx);
    static void onShowPercentPress(const char* label, bool on, void* ctx);
    static void onMidiDebugLogPress(const char* label, bool on, void* ctx);
    static void onAudioStreamPress(const char* label, bool on, void* ctx);
    static void onTestTonePress(const char* label, bool down, void* ctx);
    static void onSectionBack(void* ctx);

    Selector _menu;
    Button _open;
    Button _showPercent;
    // All three gate/use the same serial link (docs/USB_MONITOR.md) — see
    // ui_settings.h for the tradeoffs.
    Button _midiDebugLog;
    Button _audioStream;
    // Streams a locally-generated tone (serial_audio_stream.h), NOT a
    // real amy_engine::noteOn() call — confirmed on hardware this session
    // that triggering a real note from a touch button reliably crashes
    // the board (isolated to specifically "noteOn() + a real touch event
    // at the same moment" — noteOn() alone and noteOn()-while-streaming
    // both tested clean in isolation). Worth its own focused investigation
    // with real on-device debugging tools later; this sidesteps AMY
    // entirely instead so the audio pipe can still be tested safely.
    Button _testTone;
    MidiMapPanel _midiMap;
    Panel* _sections[NUM_SECTIONS];
    const char* _sectionNames[NUM_SECTIONS] = { "MIDI MAPPING" };
    int8_t _activeSection = -1; // -1 = showing the menu
    bool _sectionNeedsFullRedraw = false;
    bool _midiIndicatorLit = false; // last-drawn state, so tick() only redraws on change
};
