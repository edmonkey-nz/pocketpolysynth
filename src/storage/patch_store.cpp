#include "storage/patch_store.h"
#include "storage/sd_store.h"
#include "core/param_registry.h"
#include <ArduinoJson.h>
#include <string.h>
#include <stdio.h>

namespace {
constexpr const char* PATCH_DIR = "/patches";
constexpr const char* EXT = ".json";

struct CachedPatch {
    char name[24];
    char paramIds[patch_store::MAX_PARAMS_PER_PATCH][20];
    float paramValues[patch_store::MAX_PARAMS_PER_PATCH];
    uint8_t paramCount;
};

CachedPatch g_patches[patch_store::MAX_PATCHES];
uint8_t g_count = 0;

int8_t findByName(const char* name) {
    for (uint8_t i = 0; i < g_count; i++) {
        if (strcmp(g_patches[i].name, name) == 0) return (int8_t)i;
    }
    return -1;
}

void patchPath(char* out, size_t outSize, const char* name) {
    snprintf(out, outSize, "%s/%s%s", PATCH_DIR, name, EXT);
}

bool readPatchFile(const char* name, CachedPatch& out) {
    char path[48];
    patchPath(path, sizeof(path), name);

    char buf[2048];
    size_t len = 0;
    if (!sd_store::readFile(path, buf, sizeof(buf), &len)) return false;

    JsonDocument doc; // ArduinoJson v7 — grows as needed, no fixed capacity
    DeserializationError err = deserializeJson(doc, buf, len);
    if (err) return false;

    // Both patches and sequences use the same .json extension in separate
    // directories — that alone stops them mixing during normal use, but
    // not if a file gets copied into the wrong folder by hand (e.g. via
    // an SD card reader on a PC). A "_type" tag catches that case. Missing
    // tag = a patch saved before this check existed — still accepted.
    const char* type = doc["_type"] | "patch";
    if (strcmp(type, "patch") != 0) return false;

    strncpy(out.name, name, sizeof(out.name) - 1);
    out.name[sizeof(out.name) - 1] = '\0';
    out.paramCount = 0;
    for (JsonPairConst kv : doc.as<JsonObjectConst>()) {
        if (strcmp(kv.key().c_str(), "_type") == 0) continue; // metadata, not a param
        if (out.paramCount >= patch_store::MAX_PARAMS_PER_PATCH) break;
        strncpy(out.paramIds[out.paramCount], kv.key().c_str(), 19);
        out.paramIds[out.paramCount][19] = '\0';
        out.paramValues[out.paramCount] = kv.value().as<float>();
        out.paramCount++;
    }
    return true;
}

bool writePatchFile(const CachedPatch& p) {
    char path[48];
    patchPath(path, sizeof(path), p.name);

    JsonDocument doc;
    doc["_type"] = "patch";
    for (uint8_t i = 0; i < p.paramCount; i++) {
        doc[p.paramIds[i]] = p.paramValues[i];
    }

    char buf[2048];
    size_t len = serializeJson(doc, buf, sizeof(buf));

    // Write-through to SD immediately. CLAUDE.md §3.1 flags this as a risk
    // once audio is live — an attempted amy_stop()/amy_start()-based fix
    // was tried and reverted (see amy_engine.h note) after it caused a
    // hardware reboot instead of the freeze it was meant to fix. Back to
    // plain immediate writes until a genuinely safe fix is found.
    return sd_store::writeFile(path, buf, len);
}
} // namespace

namespace patch_store {

void preloadAll() {
    sd_store::ensureDir(PATCH_DIR);

    char names[MAX_PATCHES][24];
    uint8_t found = sd_store::listFiles(PATCH_DIR, EXT, names, MAX_PATCHES);

    g_count = 0;
    for (uint8_t i = 0; i < found; i++) {
        if (readPatchFile(names[i], g_patches[g_count])) {
            g_count++;
        }
    }
}

uint8_t count() { return g_count; }

const char* nameAt(uint8_t index) {
    return (index < g_count) ? g_patches[index].name : "";
}

bool load(const char* name) {
    int8_t idx = findByName(name);
    if (idx < 0) return false;
    CachedPatch& p = g_patches[idx];
    for (uint8_t i = 0; i < p.paramCount; i++) {
        param_registry::setById(p.paramIds[i], p.paramValues[i]);
    }
    return true;
}

bool save(const char* name) {
    if (!name || name[0] == '\0') return false;

    int8_t idx = findByName(name);
    if (idx < 0) {
        if (g_count >= MAX_PATCHES) return false;
        idx = g_count++;
    }

    CachedPatch& p = g_patches[idx];
    strncpy(p.name, name, sizeof(p.name) - 1);
    p.name[sizeof(p.name) - 1] = '\0';

    uint8_t n = param_registry::count();
    if (n > MAX_PARAMS_PER_PATCH) n = MAX_PARAMS_PER_PATCH;
    p.paramCount = n;
    for (uint8_t i = 0; i < n; i++) {
        strncpy(p.paramIds[i], param_registry::idAt(i), 19);
        p.paramIds[i][19] = '\0';
        p.paramValues[i] = param_registry::getAt(i);
    }

    return writePatchFile(p);
}

bool forEachParam(const char* name, ParamVisitor visitor, void* ctx) {
    int8_t idx = findByName(name);
    if (idx < 0) return false;
    const CachedPatch& p = g_patches[idx];
    for (uint8_t i = 0; i < p.paramCount; i++) {
        visitor(p.paramIds[i], p.paramValues[i], ctx);
    }
    return true;
}

bool remove(const char* name) {
    int8_t idx = findByName(name);
    if (idx < 0) return false;

    char path[48];
    patchPath(path, sizeof(path), name);
    sd_store::removeFile(path);

    for (uint8_t i = idx; i < g_count - 1; i++) {
        g_patches[i] = g_patches[i + 1];
    }
    g_count--;
    return true;
}

} // namespace patch_store
