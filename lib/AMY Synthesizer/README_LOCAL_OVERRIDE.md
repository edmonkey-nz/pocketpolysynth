# Local override of the AMY Synthesizer library

This directory exists so the I2S patches made during bt_bridge bring-up
survive a clean dependency reinstall (`pio pkg install`, deleting
`.pio/libdeps/`, a fresh checkout, etc.). PlatformIO's Library Dependency
Finder gives a project's own `lib/<name>/` directory priority over a
same-named library pulled via `lib_deps` (currently
`https://github.com/shorepine/amy.git` in `platformio.ini`), so this copy
is what actually gets built from now on.

Only `library.properties`, `LICENSE`, and `src/` are included — the
upstream repo's docs/tests/sounds/examples/godot/etc. (~100MB) aren't
needed to build this project and were left out.

## What's patched here, relative to upstream `shorepine/amy`

`src/i2s.c`, `esp32_setup_i2s()` (non-`AMYBOARD` branch):

1. **I2S role: `I2S_ROLE_SLAVE` (follower), not the default
   `I2S_ROLE_MASTER`.** This board follows an external I2S clock supplied
   by the `../../../bt_bridge` companion board, which acts as I2S master
   and re-transmits the audio over Bluetooth A2DP. See
   `../../INCIDENT_i2s_follower_crash.md` for the full history of getting
   this working (an init-time race, a write-time deadlock, and a
   touch/GPIO19 pin conflict were all found and fixed/worked around along
   the way).
2. **16-bit samples, not 32-bit** (`#define I2S_32BIT` commented out).
   The bt_bridge board's own I2S RX is configured for 16-bit
   (`I2S_BITS_PER_SAMPLE_16BIT`) — this must match, or the two boards'
   bit-clock-per-frame counts mismatch and `amy_engine::update()`'s first
   real-time I2S write blocks forever. Also matches every other
   `int16_t`-based assumption already made throughout this project.

**If you ever want this board to run standalone again** (no bridge
connected, audio to the onboard MAX98357A speaker only): flip
`I2S_ROLE_SLAVE` back to `I2S_ROLE_MASTER` in `src/i2s.c` (leave the
16-bit change either way — it's not role-specific). There's no runtime
toggle for this yet; it's a rebuild-and-reflash switch. A real
settings-driven toggle between standalone and bridge modes is tracked as
future work (see `../../CLAUDE.md` / project notes) — not built yet.
