#pragma once
#include <stdint.h>

// RAM cache of step-sequencer patterns (CLAUDE.md §3.1, §5, §9). Same
// preload-at-boot / write-through-for-now rules as patch_store.
//
// Step/Track/SeqPattern shape is future.md's "Sequencer data model" —
// a strict superset of a simple fixed-note-per-row design: leave every
// step's note at 0 and a track behaves exactly like drum-style
// on/off-per-cell. note/accent/slide sit unused until a melodic
// (TB-303-style) instrument reads them — no save-format migration
// needed when that happens.
namespace seq_store {

constexpr uint8_t NUM_TRACKS = 8;
constexpr uint8_t NUM_STEPS = 16;
constexpr uint8_t MAX_PATTERNS = 8;

struct Step {
    bool active = false;
    uint8_t note = 0;   // 0 = "use track's default note"
    bool accent = false;
    bool slide = false; // tie to next active step (glide)
};

struct Track {
    char instrumentName[32] = "default";
    uint8_t defaultNote = 60;
    bool muted = false;
    Step steps[NUM_STEPS];
};

struct SeqPattern {
    char name[32] = "";
    float bpm = 120.0f;
    Track tracks[NUM_TRACKS];
};

void preloadAll(); // call at boot, before amy_engine::start()

uint8_t count();
const char* nameAt(uint8_t index);

bool load(const char* name, SeqPattern& out);
bool save(const char* name, const SeqPattern& pattern); // write-through, see .cpp note
bool remove(const char* name);

} // namespace seq_store
