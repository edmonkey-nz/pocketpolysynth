#include "core/param_registry.h"
#include <string.h>

namespace {
struct Entry {
    char id[20];
    float rangeMin;
    float rangeMax;
    param_registry::GetFn getter;
    param_registry::SetFn setter;
    void* ctx;
};

Entry g_entries[param_registry::MAX_PARAMS];
uint8_t g_count = 0;
}

namespace param_registry {

bool add(const char* id, float rangeMin, float rangeMax, GetFn getter, SetFn setter, void* ctx) {
    if (g_count >= MAX_PARAMS) return false;
    for (uint8_t i = 0; i < g_count; i++) {
        if (strcmp(g_entries[i].id, id) == 0) return false; // duplicate id
    }
    Entry& e = g_entries[g_count++];
    strncpy(e.id, id, sizeof(e.id) - 1);
    e.id[sizeof(e.id) - 1] = '\0';
    e.rangeMin = rangeMin;
    e.rangeMax = rangeMax;
    e.getter = getter;
    e.setter = setter;
    e.ctx = ctx;
    return true;
}

uint8_t count() { return g_count; }

const char* idAt(uint8_t index) {
    return (index < g_count) ? g_entries[index].id : "";
}

float getAt(uint8_t index) {
    return (index < g_count) ? g_entries[index].getter(g_entries[index].ctx) : 0.0f;
}

void setAt(uint8_t index, float value) {
    if (index < g_count) g_entries[index].setter(value, g_entries[index].ctx);
}

float minAt(uint8_t index) {
    return (index < g_count) ? g_entries[index].rangeMin : 0.0f;
}

float maxAt(uint8_t index) {
    return (index < g_count) ? g_entries[index].rangeMax : 1.0f;
}

int8_t indexOf(const char* id) {
    for (uint8_t i = 0; i < g_count; i++) {
        if (strcmp(g_entries[i].id, id) == 0) return (int8_t)i;
    }
    return -1;
}

bool setById(const char* id, float value) {
    int8_t idx = indexOf(id);
    if (idx < 0) return false;
    g_entries[idx].setter(value, g_entries[idx].ctx);
    return true;
}

} // namespace param_registry
