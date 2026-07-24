#include "storage/seq_store.h"
#include "storage/sd_store.h"
#include <ArduinoJson.h>
#include <string.h>
#include <stdio.h>

namespace {
constexpr const char* SEQ_DIR = "/sequences";
constexpr const char* EXT = ".json";

struct CachedSeq {
    char name[24];
    seq_store::SeqPattern data;
};

// Full pattern data cached at boot, not just names — load() must not read
// SD at all while audio is live (CLAUDE.md §3.1 covers ANY SD access
// during I2S DMA, not just writes). save()/remove() still write straight
// through immediately, same open caveat as patch_store — see amy_engine.h.
CachedSeq g_cache[seq_store::MAX_PATTERNS];
uint8_t g_count = 0;

void patternPath(char* out, size_t outSize, const char* name) {
    snprintf(out, outSize, "%s/%s%s", SEQ_DIR, name, EXT);
}

int8_t findByName(const char* name) {
    for (uint8_t i = 0; i < g_count; i++) {
        if (strcmp(g_cache[i].name, name) == 0) return (int8_t)i;
    }
    return -1;
}

bool readSeqFile(const char* name, seq_store::SeqPattern& out) {
    char path[48];
    patternPath(path, sizeof(path), name);

    char buf[3072];
    size_t len = 0;
    if (!sd_store::readFile(path, buf, sizeof(buf), &len)) return false;

    JsonDocument doc;
    if (deserializeJson(doc, buf, len)) return false;

    // Both patches and sequences use the same .json extension in separate
    // directories — that alone stops them mixing during normal use, but
    // not if a file gets copied into the wrong folder by hand (e.g. via
    // an SD card reader on a PC). A "_type" tag catches that case. Missing
    // tag = a sequence saved before this check existed — still accepted.
    const char* type = doc["_type"] | "sequence";
    if (strcmp(type, "sequence") != 0) return false;

    out = seq_store::SeqPattern{};
    strncpy(out.name, name, sizeof(out.name) - 1);
    out.name[sizeof(out.name) - 1] = '\0';
    out.bpm = doc["bpm"] | 120.0f;

    JsonArrayConst tracksArr = doc["tracks"].as<JsonArrayConst>();
    uint8_t t = 0;
    for (JsonObjectConst trackObj : tracksArr) {
        if (t >= seq_store::NUM_TRACKS) break;
        seq_store::Track& track = out.tracks[t];
        const char* instName = trackObj["inst"] | "default";
        strncpy(track.instrumentName, instName, sizeof(track.instrumentName) - 1);
        track.instrumentName[sizeof(track.instrumentName) - 1] = '\0';
        track.defaultNote = trackObj["note"] | 60;
        track.muted = trackObj["mute"] | false;

        // Steps are packed as [active,note,accent,slide] arrays, not
        // objects — 128 cells as objects would blow well past a
        // reasonably stack-sized JSON buffer.
        JsonArrayConst stepsArr = trackObj["steps"].as<JsonArrayConst>();
        uint8_t s = 0;
        for (JsonArrayConst stepArr : stepsArr) {
            if (s >= seq_store::NUM_STEPS) break;
            seq_store::Step& step = track.steps[s];
            step.active = stepArr[0] | false;
            step.note = stepArr[1] | 0;
            step.accent = stepArr[2] | false;
            step.slide = stepArr[3] | false;
            s++;
        }
        t++;
    }
    return true;
}

bool writeSeqFile(const seq_store::SeqPattern& pattern) {
    JsonDocument doc;
    doc["_type"] = "sequence";
    doc["bpm"] = pattern.bpm;
    JsonArray tracksArr = doc["tracks"].to<JsonArray>();
    for (uint8_t t = 0; t < seq_store::NUM_TRACKS; t++) {
        const seq_store::Track& track = pattern.tracks[t];
        JsonObject trackObj = tracksArr.add<JsonObject>();
        trackObj["inst"] = track.instrumentName;
        trackObj["note"] = track.defaultNote;
        trackObj["mute"] = track.muted;
        JsonArray stepsArr = trackObj["steps"].to<JsonArray>();
        for (uint8_t s = 0; s < seq_store::NUM_STEPS; s++) {
            const seq_store::Step& step = track.steps[s];
            JsonArray stepArr = stepsArr.add<JsonArray>();
            stepArr.add(step.active);
            stepArr.add(step.note);
            stepArr.add(step.accent);
            stepArr.add(step.slide);
        }
    }

    char path[48];
    patternPath(path, sizeof(path), pattern.name);

    char buf[3072];
    size_t len = serializeJson(doc, buf, sizeof(buf));

    // Write-through to SD immediately: same caveat as patch_store::save()
    // — see amy_engine.h's note. An attempted pause/resume-audio fix was
    // tried and reverted after it caused a hardware reboot instead.
    return sd_store::writeFile(path, buf, len);
}
} // namespace

namespace seq_store {

void preloadAll() {
    sd_store::ensureDir(SEQ_DIR);
    char names[MAX_PATTERNS][24];
    uint8_t found = sd_store::listFiles(SEQ_DIR, EXT, names, MAX_PATTERNS);

    g_count = 0;
    for (uint8_t i = 0; i < found; i++) {
        if (readSeqFile(names[i], g_cache[g_count].data)) {
            strncpy(g_cache[g_count].name, names[i], sizeof(g_cache[g_count].name) - 1);
            g_cache[g_count].name[sizeof(g_cache[g_count].name) - 1] = '\0';
            g_count++;
        }
    }
}

uint8_t count() { return g_count; }

const char* nameAt(uint8_t index) {
    return (index < g_count) ? g_cache[index].name : "";
}

bool load(const char* name, SeqPattern& out) {
    int8_t idx = findByName(name);
    if (idx < 0) return false;
    out = g_cache[idx].data; // RAM cache only — no SD access while audio is live
    return true;
}

bool save(const char* name, const SeqPattern& pattern) {
    if (!name || name[0] == '\0') return false;

    SeqPattern toSave = pattern;
    strncpy(toSave.name, name, sizeof(toSave.name) - 1);
    toSave.name[sizeof(toSave.name) - 1] = '\0';

    bool ok = writeSeqFile(toSave);
    if (ok) {
        int8_t idx = findByName(name);
        if (idx < 0) {
            if (g_count >= MAX_PATTERNS) return false;
            idx = g_count++;
            strncpy(g_cache[idx].name, name, sizeof(g_cache[idx].name) - 1);
            g_cache[idx].name[sizeof(g_cache[idx].name) - 1] = '\0';
        }
        g_cache[idx].data = toSave; // keep the RAM cache in sync so load() sees it immediately
    }
    return ok;
}

bool remove(const char* name) {
    char path[48];
    patternPath(path, sizeof(path), name);
    if (!sd_store::removeFile(path)) return false;

    int8_t idx = findByName(name);
    if (idx >= 0) {
        for (uint8_t i = idx; i < g_count - 1; i++) g_cache[i] = g_cache[i + 1];
        g_count--;
    }
    return true;
}

} // namespace seq_store
