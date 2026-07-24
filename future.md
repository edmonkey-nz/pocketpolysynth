# future.md — Instrument Roadmap (multi-synth expansion)

Not part of the initial build order in `docs/GETTING_STARTED.md §7`. This
is reference material for when milestone 13 ("more instruments") is
reached — read alongside `CLAUDE.md §5`'s `Instrument` interface and
`param_registry` design.

---

## Context / why this file exists

`CLAUDE.md` describes an extendable `Instrument` interface so synth types
beyond the default AMY poly synth (TB-303-style, Moog-style, etc.) can be
added as self-contained modules. Before building those, it's worth being
explicit about **which of our existing knobs actually transfer to each
new instrument type, and which need genuinely new parameters** — several
of these imply new synthesis behavior, not just a new knob label on
something AMY can already do.

**8-0-8 / drum-machine-style instruments are deliberately out of scope
here.** A drum machine isn't "one voice with knobs" — it's a collection
of separate small circuits (kick/snare/hihat/etc.), each with its own
bespoke 2-3 params, closer to a bank of tiny instruments than a single
synth voice. It doesn't fit the param_registry model below and needs its
own data model + panel design if/when it's tackled. Treat it as a
separate future initiative, not part of this list.

## What the current generic poly synth already has

Waveform select, Detune, Fine, Filter Cutoff/Resonance/Type, full ADSR
(Attack/Decay/Sustain/Release), LFO Rate/Depth/Target, Reverb/Chorus/Echo
mix, Master Volume, Pan, 3-band EQ.

Every instrument below reuses some subset of this list — noted per entry
— plus its own new parameters.

---

## 1. TB-303 (acid bass)

**Reuses:** filter cutoff, resonance, waveform (saw/square)

**New parameters:**
- **Accent** — per-note emphasis; boosts volume AND kicks filter
  cutoff/resonance up together. This is a compound modulation, not a
  simple volume knob — verify AMY can drive filter params from a
  per-note accent value, not just velocity-to-volume.
- **Slide/Glide time** — pitch glide between consecutive notes.
- **Env Mod amount** — how much the envelope sweeps the filter,
  independent of the filter cutoff knob itself.

**Architectural requirement, not a knob:** the 303 is monophonic. This
instrument needs a mono voice-allocation mode, not just new params —
confirm how the `Instrument` interface should express "this instrument
type is monophonic" before building it.

---

## 2. Minimoog / Moog-style (classic analog lead/bass)

**Reuses:** detune, filter cutoff/resonance, ADSR

**New parameters:**
- **Filter Drive / Overdrive** — the ladder filter's signature
  saturation. Requires AMY to actually support a driven/saturating
  filter model to sound authentic — verify before assuming this is
  "just a knob."
- **Oscillator Mix** — separate level knobs per oscillator (osc1/2/3),
  replacing the single current waveform selector with a real multi-osc
  mix for this instrument.
- **Filter Env Amount** — separate from the amp envelope; how much the
  envelope sweeps the filter specifically.
- **Glide/Portamento time.**

---

## 3. Juno-106 style (warm chorus poly)

**Reuses:** filter, ADSR; existing Chorus mix knob can likely be reused
directly for this instrument's character.

**New parameters:**
- **PWM Depth** — pulse-width modulation amount.
- **PWM Source** — LFO vs. manual/envelope control of PWM.
- **Sub-oscillator level** — one octave below the main oscillator.

---

## 4. DX7 style (FM synthesis) — largest departure from current model

Doesn't fit the subtractive-synth param set at all. A real DX7 has
**6 operators**, each with its own ratio and output level (ideally its
own envelope too), connected via one of 32 fixed "algorithms."

**New parameters (a separate param set, not additions to the existing one):**
- **Algorithm select.**
- Per operator (×6): **Ratio**, **Output Level**, ideally its own
  envelope.
- **Feedback amount.**

**OPEN QUESTION — verify before committing to this one:** it hasn't been
confirmed whether the installed AMY version's FM oscillator support is
deep enough for genuine 6-operator/32-algorithm patches, or something
more limited. Recommend prototyping AMY's FM capability in isolation
(no UI) before designing a panel around it — this may turn out to be the
highest-effort, lowest-certainty instrument on this list.

---

## 5. Prophet-5 style (poly analog with mod routing)

**Reuses:** filter, ADSR, detune

**New parameters:**
- **Poly-Mod Amount** — osc2 or filter-env modulating osc1 pitch or
  filter cutoff; this is a routing amount, not a plain value — needs a
  defined modulation-matrix-style source/destination, even if minimal.
- **Unison Detune Spread.**
- **Oscillator Sync** (on/off).

---

## 6. SH-101 / ARP Odyssey style (mono lead)

**Reuses:** filter, ADSR, waveform

**New parameters:**
- **Sample & Hold rate/depth.**
- **Ring Modulator amount.**
- **Sub-oscillator level/octave.**
- **Glide time.**

---

## Consolidated new-parameter list (deduplicated)

Register these in `param_registry` as they come up — several are shared
across multiple instruments, so implementing once covers more than one
future instrument module.

| New param | Used by |
|---|---|
| Accent | 303 |
| Slide/Glide time | 303, Moog, SH-101 |
| Env Mod (filter env amount) | 303, Moog |
| Filter Drive | Moog |
| Oscillator Mix (osc1/2/3 levels) | Moog |
| PWM Depth + Source | Juno |
| Sub-osc level | Juno, SH-101 |
| Unison Detune Spread | Prophet-5 |
| Oscillator Sync | Prophet-5 |
| Poly-Mod Amount | Prophet-5 |
| Sample & Hold rate/depth | SH-101 |
| Ring Mod amount | SH-101 |
| *(FM operator set — separate model, see §4)* | DX7 |

~11 new scalar params cover 5 of the 6 instruments above; DX7 needs its
own operator-based param model as noted.

---

## Sequencer data model (relevant to milestone 11)

The build order in `docs/GETTING_STARTED.md §7` already includes a step
sequencer with save/load (milestone 11). This section defines the data
model to build it with — worth locking in now, before patterns exist,
rather than migrating a save-file format later once the TB-303-style
instrument (above) needs melodic/per-step data the simple version can't
hold.

### What a simpler "row = instrument, fixed note per row" design gets right
A drum-style pattern sequencer — 8 tracks × 16 steps, each track playing
one fixed note repeatedly, on/off toggle per cell — is a proven, simple
paradigm and is fine for drum-style patterns. The **operational storage
pattern** (preload all sequences into RAM at boot before audio starts;
flush to SD only at a safe point, same rules as `CLAUDE.md §3.1`/§9) is
correct and should be reused unchanged regardless of which data shape is
chosen below.

### Why fixed-note-per-row isn't enough on its own
A melodic or bassline pattern (exactly what the TB-303-style instrument
needs) requires **different notes on different steps of the same
track**, plus two things a fixed-note-per-row design has no room for:
- **Accent** per step (§1's 303 param — needs to be settable per STEP,
  not just a global knob)
- **Slide/tie** per step (glide to the next note only on some steps)

### Recommended data model
A strict superset of the simple design — leave every step's `note` at 0
and it behaves exactly like fixed-note-per-row; set individual step
notes and melodic/acid-style patterns become possible on the same track.
`accent`/`slide` sit unused until a 303-style instrument reads them — no
future schema break needed.

```cpp
struct Step {
    bool    active   = false;
    uint8_t note     = 0;      // 0 = "use track's default note" (drum-style behavior)
    bool    accent   = false;  // ignored by instruments that don't support it
    bool    slide    = false;  // tie to next active step (glide), ignored if N/A
};

struct Track {
    char    instrumentName[32];  // which saved patch/instrument this row plays
    uint8_t defaultNote = 60;    // used when a step's note == 0
    bool    muted    = false;
    Step    steps[16];
};

struct SeqPattern {
    char  name[32];
    float bpm;
    Track tracks[8];   // same 8x16 shape as the simple design
};
```

### Optional additions worth considering at the same time (cheap now)
- **Pattern banks** — A/B/C/D pattern slots switchable live, common on
  real step sequencers, rather than one sequence per save file. Same
  RAM-cache pattern, just multiple `SeqPattern`s cached instead of one.
- **Per-track mute** — trivial (already included in `Track` above),
  useful immediately even before any melodic instrument exists.

### Action for Claude Code
Build the sequencer (milestone 11) around this `Step`/`Track`/
`SeqPattern` shape from the start, including the save/load JSON format,
rather than the simpler fixed-note-per-row version — avoids a save-file
migration once instrument modules from §1-6 above are added.

---

## Panel architecture implication

`CLAUDE.md §5` currently describes fixed panel files with specific named
knobs (`osc_panel.h`, `filter_panel.h`, etc.) — that's fine for the
single generic poly synth in the initial build order, but it doesn't
stretch to "each instrument type exposes different controls." Before
building the second instrument module:
- Panels should be able to lay themselves out from **the active
  instrument's registered param list**, rather than every panel
  hardcoding a fixed set of knobs.
- Doesn't need to be a fully generic/auto-generated layout engine —
  even a simple per-instrument-family panel variant (a "303 panel," a
  future "Moog panel") driven by that instrument's own param list is
  enough, and considerably easier to build well than a fully dynamic
  layout system.
- Treat TB-303 (monophonic + slide/accent) as the real test of whether
  the `Instrument` interface and panel approach are flexible enough —
  it's deliberately one of the harder shapes to fit. If it works
  cleanly, the others on this list should follow with less friction.