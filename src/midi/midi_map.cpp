#include "midi/midi_map.h"
#include "storage/sd_store.h"
#include "core/param_registry.h"
#include <ArduinoJson.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

namespace {
constexpr const char* CONFIG_DIR = "/config";
constexpr const char* MIDIMAP_PATH = "/config/midimap.json";

struct Binding {
    uint8_t cc;
    char paramId[20];
};

Binding g_bindings[midi_map::MAX_BINDINGS];
uint8_t g_count = 0;

bool g_learning = false;
char g_learnParamId[20] = {};

int8_t findByCC(uint8_t cc) {
    for (uint8_t i = 0; i < g_count; i++) {
        if (g_bindings[i].cc == cc) return (int8_t)i;
    }
    return -1;
}

void save() {
    JsonDocument doc;
    char key[4];
    for (uint8_t i = 0; i < g_count; i++) {
        snprintf(key, sizeof(key), "%d", g_bindings[i].cc);
        doc[key] = g_bindings[i].paramId;
    }
    char buf[1024];
    size_t len = serializeJson(doc, buf, sizeof(buf));

    // Write-through to SD immediately: same caveat as patch_store::save()
    // — see amy_engine.h's note. An attempted pause/resume-audio fix was
    // tried and reverted after it caused a hardware reboot instead.
    sd_store::writeFile(MIDIMAP_PATH, buf, len);
}
} // namespace

namespace midi_map {

void preloadAll() {
    sd_store::ensureDir(CONFIG_DIR);
    g_count = 0;

    char buf[1024];
    size_t len = 0;
    if (!sd_store::readFile(MIDIMAP_PATH, buf, sizeof(buf), &len)) return;

    JsonDocument doc;
    if (deserializeJson(doc, buf, len)) return;

    for (JsonPairConst kv : doc.as<JsonObjectConst>()) {
        if (g_count >= MAX_BINDINGS) break;
        g_bindings[g_count].cc = (uint8_t)atoi(kv.key().c_str());
        strncpy(g_bindings[g_count].paramId, kv.value().as<const char*>(), 19);
        g_bindings[g_count].paramId[19] = '\0';
        g_count++;
    }
}

bool bind(uint8_t cc, const char* paramId) {
    int8_t idx = findByCC(cc);
    if (idx < 0) {
        if (g_count >= MAX_BINDINGS) return false;
        idx = g_count++;
    }
    g_bindings[idx].cc = cc;
    strncpy(g_bindings[idx].paramId, paramId, 19);
    g_bindings[idx].paramId[19] = '\0';
    save();
    return true;
}

bool unbind(uint8_t cc) {
    int8_t idx = findByCC(cc);
    if (idx < 0) return false;
    for (uint8_t i = idx; i < g_count - 1; i++) g_bindings[i] = g_bindings[i + 1];
    g_count--;
    save();
    return true;
}

const char* paramForCC(uint8_t cc) {
    int8_t idx = findByCC(cc);
    return (idx >= 0) ? g_bindings[idx].paramId : nullptr;
}

uint8_t count() { return g_count; }
uint8_t ccAt(uint8_t index) { return (index < g_count) ? g_bindings[index].cc : 0; }
const char* paramIdAt(uint8_t index) { return (index < g_count) ? g_bindings[index].paramId : ""; }

void startLearn(const char* paramId) {
    strncpy(g_learnParamId, paramId, sizeof(g_learnParamId) - 1);
    g_learnParamId[sizeof(g_learnParamId) - 1] = '\0';
    g_learning = true;
}

void cancelLearn() { g_learning = false; }
bool isLearning() { return g_learning; }
const char* learningParamId() { return g_learnParamId; }

void onCC(uint8_t cc, uint8_t value) {
    if (g_learning) {
        bind(cc, g_learnParamId);
        g_learning = false;
        return;
    }

    const char* paramId = paramForCC(cc);
    if (!paramId) return;

    int8_t idx = param_registry::indexOf(paramId);
    if (idx < 0) return;

    float t = value / 127.0f;
    float scaled = param_registry::minAt(idx) + t * (param_registry::maxAt(idx) - param_registry::minAt(idx));
    param_registry::setAt(idx, scaled);
}

} // namespace midi_map
