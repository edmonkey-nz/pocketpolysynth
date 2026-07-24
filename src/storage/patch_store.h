#pragma once
#include <stdint.h>

// RAM cache of patches (CLAUDE.md §3.1, §5, §9). preloadAll() does every
// SD read at boot; nothing else in this module touches SD except save()/
// remove() writing through — see the note in patch_store.cpp about what
// must change once an audio engine exists.
namespace patch_store {

constexpr uint8_t MAX_PATCHES = 32;
constexpr uint8_t MAX_PARAMS_PER_PATCH = 32; // matches param_registry::MAX_PARAMS

void preloadAll(); // call at boot, before any future amy_engine.start()

uint8_t count();
const char* nameAt(uint8_t index);

bool load(const char* name);   // applies values via param_registry::setById
bool save(const char* name);   // snapshots current param_registry values
bool remove(const char* name);

// Visits every stored (id, value) pair of a patch without touching
// param_registry — for a consumer that needs a patch's raw values applied
// somewhere OTHER than the live main synth (e.g. a sequencer track's own
// independent instrument). Returns false if the patch doesn't exist.
using ParamVisitor = void (*)(const char* id, float value, void* ctx);
bool forEachParam(const char* name, ParamVisitor visitor, void* ctx);

} // namespace patch_store
