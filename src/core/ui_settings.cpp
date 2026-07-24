#include "core/ui_settings.h"
#include "storage/sd_store.h"
#include <ArduinoJson.h>
#include <Arduino.h>

namespace {
constexpr const char* CONFIG_DIR = "/config";
constexpr const char* PATH = "/config/ui_settings.json";
constexpr uint32_t SAVE_DEBOUNCE_MS = 1500;

bool g_showKnobPercent = false; // hidden by default, per user preference
bool g_midiDebugLog = true;     // matches the old compile-time default
bool g_audioStreamEnabled = false;

// SD access while AMY's I2S DMA is running risks heap corruption
// (CLAUDE.md §3.1). A single occasional write (a deliberate patch/sequence
// save) hasn't reliably crashed elsewhere in this project, but these
// toggle buttons invite rapid repeated taps — confirmed on hardware to
// reliably crash after ~4 writes within a couple seconds. Debouncing
// coalesces a burst of toggles into one write, issued after things go
// quiet, instead of one write per tap.
uint32_t g_pendingSaveAtMs = 0; // 0 = no pending save

void requestSave() {
    g_pendingSaveAtMs = millis() + SAVE_DEBOUNCE_MS;
}

void save() {
    JsonDocument doc;
    doc["showKnobPercent"] = g_showKnobPercent;
    doc["midiDebugLog"] = g_midiDebugLog;
    doc["audioStreamEnabled"] = g_audioStreamEnabled;
    char buf[128];
    size_t len = serializeJson(doc, buf, sizeof(buf));
    sd_store::writeFile(PATH, buf, len);
}
} // namespace

namespace ui_settings {

void preloadAll() {
    sd_store::ensureDir(CONFIG_DIR);

    char buf[128];
    size_t len = 0;
    if (!sd_store::readFile(PATH, buf, sizeof(buf), &len)) return;

    JsonDocument doc;
    if (deserializeJson(doc, buf, len)) return;
    if (doc["showKnobPercent"].is<bool>()) {
        g_showKnobPercent = doc["showKnobPercent"];
    }
    if (doc["midiDebugLog"].is<bool>()) {
        g_midiDebugLog = doc["midiDebugLog"];
    }
    if (doc["audioStreamEnabled"].is<bool>()) {
        g_audioStreamEnabled = doc["audioStreamEnabled"];
    }
}

void tick() {
    if (g_pendingSaveAtMs != 0 && millis() >= g_pendingSaveAtMs) {
        g_pendingSaveAtMs = 0;
        save();
    }
}

bool showKnobPercent() { return g_showKnobPercent; }

void setShowKnobPercent(bool show) {
    if (show == g_showKnobPercent) return;
    g_showKnobPercent = show;
    requestSave();
}

bool midiDebugLog() { return g_midiDebugLog; }

void setMidiDebugLog(bool on) {
    if (on == g_midiDebugLog) return;
    g_midiDebugLog = on;
    requestSave();
}

bool audioStreamEnabled() { return g_audioStreamEnabled; }

void setAudioStreamEnabled(bool on) {
    if (on == g_audioStreamEnabled) return;
    g_audioStreamEnabled = on;
    requestSave();
}

} // namespace ui_settings
