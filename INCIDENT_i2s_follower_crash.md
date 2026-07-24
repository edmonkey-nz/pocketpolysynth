# Incident: I2S follower-mode change crashed the main board (boot loop)

Written during `bt_bridge` companion-board bring-up. This board (the
main synth, ESP32-S3) started boot-looping with Guru Meditation errors
after a change made to support the bridge board. **Current state: main
board is back to a clean, stable boot (see "Current status" below).**
This doc exists so you can pick up the remaining, unresolved thread —
getting I2S follower mode working — without re-deriving what's already
been learned.

## Background: why any of this changed

`../bt_bridge/` is a second ESP32 board that taps this board's I2S bus
to re-transmit audio over Bluetooth (this S3 chip can't do Bluetooth
Classic/A2DP itself). The original design had this board (S3) as I2S
**master** and the bridge as I2S **slave/receiver** — a pure passive
tap, this board completely unaware the bridge exists.

That didn't work: classic ESP32's I2S peripheral in slave/RX mode
proved unreliable on real hardware (confirmed via raw GPIO probing,
ruling out wiring; ruled out both I2S driver generations, RX-only and
RXTX modes, APLL on/off — see `../bt_bridge/CLAUDE.md` §0 for the full
trail). This is a documented, known limitation, not a config mistake —
an `arduino-audio-tools` maintainer confirmed directly: "You can't use
I2S between two ESP32 to transmit audio reliably."

**Decision made:** swap roles. Bridge becomes I2S master, this board
becomes a follower/slave. This was an explicit, discussed tradeoff:
this board's onboard speaker now depends on the bridge being connected
and powered (they share one clock). That tradeoff was accepted — it is
NOT the bug this doc is about.

## What broke

The follower-mode change was made as a **direct edit to the vendored
AMY library copy** (not this repo's own code):
`.pio/libdeps/esp32-8048S050C/AMY Synthesizer/src/i2s.c`,
`esp32_setup_i2s()` (the non-`AMYBOARD` branch, which is what this
project's `platformio.ini` actually builds — no `AMYBOARD`/
`AMYBOARD_ARDUINO` build flag is set). One line changed:

```c
// was: I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER)
i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_SLAVE);
```

Everything else in that function was left as-is — same
`I2S_STD_CLK_DEFAULT_CONFIG(AMY_SAMPLE_RATE)` clock config, same GPIO
assignments, no MCLK.

After flashing this and restarting the board, it boot-looped:
`Guru Meditation Error` — first `StoreProhibited`, then on subsequent
reboots `InstrFetchProhibited` **with PC = 0x00000000** (jumped through
a null function pointer) and `Interrupt wdt timeout on CPU1`, with a
corrupted backtrace on one iteration ("Re-entered core dump!"). That
crash signature — different exception type each reboot, PC landing at
exactly 0 — is characteristic of heap/state corruption, not a simple
blocking wait.

## Two separate causes were tangled together — both matter

**Cause 1 — the follower-mode config is genuinely incomplete/unstable.**
The one-line role flip leaves `clk_cfg` using
`I2S_STD_CLK_DEFAULT_CONFIG`, which is written assuming this board
generates its own clock (master). There's a second, already-working
slave-mode implementation in the SAME file, under the `AMYBOARD`/
`AMYBOARD_ARDUINO` branch (`esp32_setup_i2s()`, ~line 130), built for a
different board that uses an external PCM9211 codec as I2S follower.
That one explicitly sets:
```c
.clk_cfg = {
    .sample_rate_hz = AMY_SAMPLE_RATE,
    .clk_src = I2S_CLK_SRC_EXTERNAL,
    .ext_clk_freq_hz = AMY_SAMPLE_RATE * 512,
    .mclk_multiple = 512,
},
```
plus specific `slot_cfg` fields (`ws_width`, `bit_shift`, etc.) not
present in the branch we patched. This is the right reference to adapt
from — **not to copy verbatim**, since that branch assumes an external
MCLK from a codec chip, which our simpler BCLK/WS-only bridge setup
doesn't provide. The right fix likely needs figuring out what `clk_src`
is valid for a follower with no MCLK on the S3's I2S peripheral
(`SOC_I2S_HW_VERSION_2`), not just leaving it at the master-oriented
default. This part is still unresolved — flagged for follow-up, not
fixed.

**Cause 2 — dual I2S masters, actual electrical bus contention.**
While diagnosing cause 1, the bridge board was reflashed back-and-forth
and was left running continuously as I2S **master** (BCLK/LRCLK as
active outputs) from earlier bridge-side testing. When this board's
follower-mode patch was reverted back to `I2S_ROLE_MASTER` to try to
get back to a known-good state, the crash **did not go away** —
because now BOTH boards were simultaneously driving BCLK/LRCLK as
outputs on the same physically-wired pins. That's a real electrical
conflict, not a software bug, and it's exactly what the ORIGINAL
CLAUDE.md warned about under "bus contention" (just from the opposite
direction than originally anticipated). This second cause is what was
actually still crashing the board even after the AMY patch was
reverted — confirmed by putting the bridge into a safe idle state
(GPIO26/25/27 as plain inputs, no I2S peripheral running at all), at
which point this board booted cleanly on the first try.

**Takeaway for next time:** whenever flipping either board's I2S
master/slave role for testing, make sure the OTHER board is not
simultaneously configured as master. A contention crash and a
config-bug crash can look identical (both manifest as Guru Meditation
errors) — don't assume it's the code change you just made without
checking what the other board is currently doing.

## Current status (as of this doc)

- **Main board (this project):** AMY's vendored `i2s.c` is reverted to
  `I2S_ROLE_MASTER` (original, stable config). Confirmed clean boot to
  `"[PocketPolySynth] ready (skeleton)"`, no crash.
- **Bridge board:** flashed to a safe idle state — I2S pins set as
  plain high-impedance inputs, no I2S peripheral running, so it cannot
  contend on the clock lines. See `../bt_bridge/src/main.cpp`.
- **Net effect:** this board is back to fully standalone, original
  behavior. The bridge is present but electrically inert right now.

## 2026-07-23 update: root cause found — GPIO19 conflict, not a clk_cfg bug

Re-attempted the follower-mode patch with the bridge board genuinely
present and confirmed running as I2S master beforehand (no dual-master
contention this time — verified by testing all four combinations below).
Findings:

1. **Cause 1 from the original writeup (bad `clk_cfg` for slave mode) was
   a red herring.** The naive one-line role flip (`I2S_ROLE_MASTER` →
   `I2S_ROLE_SLAVE`, `clk_cfg`/`slot_cfg` otherwise UNCHANGED from master
   mode) is correct for this no-MCLK setup — `I2S_CLK_SRC_DEFAULT` only
   supplies an internal sampling reference, not the external bit clock
   itself; `I2S_CLK_SRC_EXTERNAL` (the AMYBOARD branch) is for a real
   external MCLK signal from a codec chip, which this bridge setup
   doesn't have and doesn't need.
2. **There IS a real init-time race**, separate from the above: if the
   bridge's clock is already toggling on BCLK/WS at the moment this
   board's `i2s_channel_init_std_mode()`/`enable()` run, it crashes
   reliably (Guru Meditation, InstrFetchProhibited, PC=0) — every boot.
   If this board finishes its own I2S init FIRST and the bridge's clock
   only starts afterward, no crash occurs. Fixed with a 5-second startup
   delay in the bridge's firmware (`../bt_bridge/src/main.cpp`) before it
   enables its I2S master channel, giving this board's boot sequence
   (splash, SD mount, preload — reaches its own I2S init ~1.3-1.5s in)
   a wide margin to finish first. Confirmed clean even with both boards
   reset simultaneously.
3. **The actual, still-blocking problem: GPIO19 is BOTH `I2S_BCLK` and
   `TOUCH_SDA`** (see `src/hardware/pins.h`). In master mode this board
   drives BCLK itself and I2C sharing the pin has coexisted fine all
   session (touch has always worked while audio plays). In follower mode,
   GPIO19 becomes a dedicated I2S clock INPUT claimed by the peripheral,
   and `touch::init()`'s `gt911.begin()` (I2C claim on the same physical
   pin) crashes the board every time — confirmed by isolating touch out
   of the boot sequence entirely (`DIAGNOSTIC_SKIP_TOUCH_INIT` in
   `main.cpp`): with touch skipped, follower mode boots clean, the bridge
   reads consistent zero-signal RX with the main board idle, AND real
   audio plays cleanly (`amy_engine::noteOn()`/`noteOff()` via the
   existing diagnostic note-on test) with no crash. Re-enabling
   `touch::init()` reproduces the crash immediately, every time, with I2S
   in follower mode — and does NOT reproduce it in master mode. This was
   cross-checked against dual-master contention as a possible confound
   (the bridge board must be genuinely idle, not just "reverted," to test
   master-mode + touch cleanly) and holds up as a distinct, separate
   cause from contention.

**Net effect: follower mode is NOT safe to ship as-is.** It works
correctly at the I2S/audio level (confirmed: clean init, clean silent RX,
real note audio all worked once touch was out of the picture) but
touch input is currently incompatible with it. This is a genuine
electrical/peripheral-ownership conflict — one physical pin can't serve
as both a dedicated I2S clock input and an I2C SDA line at once — not a
software ordering or config bug, so it isn't fixable with more delays or
retries. Fixing it for real needs touch's SDA physically rewired off
GPIO19 to a free GPIO (non-trivial: OPI PSRAM already claims a chunk of
this board's GPIO range, so a free pin needs to be chosen carefully), OR
an entirely different bridge transport that doesn't require the S3 to
give up BCLK as an output at all (e.g., streaming audio to the bridge
over a dedicated UART link instead of I2S, sidestepping this whole class
of pin-sharing/clock-role problem — worth considering given classic
ESP32's I2S slave mode was already independently ruled out as unreliable
for the original master/slave direction).

**Current status:** main board reverted to `I2S_ROLE_MASTER` (stable,
touch fully working) — see `i2s.c`. Bridge board reverted to its safe
idle firmware (`../bt_bridge/src/main.cpp`, no I2S peripheral running).
`DIAGNOSTIC_NOTE_ON_TEST` and `DIAGNOSTIC_SKIP_TOUCH_INIT` both back to
`0` in `main.cpp`.

## What's still unresolved / next steps

1. This board is back on I2S **master** — the bridge-reads-audio-
   reliably goal (confirmed working earlier, 512 bytes/cycle, zero
   timeouts) required this board to be a **follower**. That fix needs
   to be redone, correctly this time — likely starting from figuring
   out the right `clk_src`/`clk_cfg` for a no-MCLK follower on the S3,
   using the AMYBOARD branch as a reference point, not a template to
   copy blindly.
2. The AMY patch (whichever version ends up correct) currently lives
   only in `.pio/libdeps/.../AMY Synthesizer/src/i2s.c` — a build-cache
   directory excluded from git (see `.gitignore`). It will be silently
   lost on a clean library reinstall. Before this is durable, move it
   to either a fork of `shorepine/amy` pinned in this project's
   `platformio.ini` `lib_deps`, or a local `lib/` directory override
   (PlatformIO gives project-local `lib/` folders priority over
   `lib_deps`-downloaded copies of the same library name).
3. Live-audio confirmation (an actual note audible through the
   bridge's Bluetooth path) is still outstanding — was blocked on
   getting I2S RX working at all, which is now done on the bridge side
   but currently disabled again pending #1 above.
4. Once follower mode is stable, re-verify the "Invalid IO 255"
   `pinMode()` errors during boot (visible in every log in this doc,
   around the `touch::init()` step) aren't hiding a real problem —
   they appear to be harmless/pre-existing (present before any of this
   incident too) but haven't been root-caused.

## 2026-07-24 update: GPIO0 touch rework attempted, reverted — touch needs a physical jumper repair

Attempted the "rewire touch off GPIO19" fix from the previous update, using
GPIO0 as the new SDA pin (chosen after subagent research confirmed the
S3's actual strapping pins are GPIO0/3/45/46, not the classic ESP32 set —
GPIO0 only needs to be high for ~3ms at reset, then is a free GPIO).
Traced the touch flex to GPIO19 via multimeter continuity against the P3
header; found R4 (4.7k pull-up, "472") sits as a side-branch off the
through-trace, not inline — so the cut was made on the through-trace
itself (flex pin 2 → P3/GPIO19), near R4's pad, intending to free GPIO19
while a new bodge wire ran GPIO0 → the flex side.

Result: crashed identically to the original GPIO19/touch/I2S conflict.
The wire was removed. **After fully reverting firmware** (`pins.h`
TOUCH_SDA=19, `i2s.c` I2S_ROLE_MASTER — both confirmed via a forced clean
rebuild, `rm -rf .pio/build`, to rule out stale cache) **the board still
crashed at `touch::init()`** — strong evidence the cut trace was never
re-bridged, i.e. touch is now physically disconnected from GPIO19 (not a
software regression: this exact config was stable all session before that
day's soldering).

**Fix applied for now:** `touch::init()`/`touch::poll()` wrapped in
`#if 0` in `main.cpp`, both call sites. Confirmed via clean rebuild this
restores a fully stable boot with working standalone audio (`i2s.c` back
to `I2S_ROLE_MASTER`, no bt_bridge dependency).

**GPIO17/18/19 electrical health separately re-confirmed** (unrelated to
touch): temporarily flipped back to follower mode + a one-shot test note,
observed via a standalone I2S level-meter bridge firmware — clean
peak=0→11000s transition, zero read errors. The three I2S pins were not
damaged by any of the day's soldering.

**Physical repair needed before re-enabling touch:** bridge the cut
through-trace with a short jumper wire across the same two points
(flex-side pad ↔ P3/GPIO19-side pad) — this undoes the cut rather than
reworking to GPIO0 (that path is abandoned pending a decision on the
board-swap architecture below). Confirm continuity with a multimeter
before repowering. Once bridged, remove the `#if 0` guards in `main.cpp`
around `touch::init()`/`touch::poll()`.

**Current status:** main board stable — standalone audio (I2S master),
touch disabled, GPIO0 unused/unconnected. Bridge board stable — real A2DP
source firmware, pairs to "JBL TUNE520BT", confirmed audible.

## Open architectural decision: board-swap (not yet started)

Discussed, not implemented: instead of fixing follower-mode + touch
sharing GPIO19, swap roles entirely — classic ESP32 (bridge) runs AMY +
Bluetooth A2DP directly, S3 becomes a touchscreen/SD/sequencer controller
only, talking to the bridge over a repurposed UART link on the existing
3-wire + GND inter-board cabling (main GPIO17/18 ↔ bridge GPIO27/25;
GPIO19 goes back to being touch-only, no sharing). This removes the
GPIO19 conflict at the root instead of working around it, at the cost of
a real rework: patch/param/sequencer messages need a wire protocol, and
the classic ESP32 has much less RAM for AMY's voice pool than the S3 (a
WROVER module — adds 4-8MB PSRAM over plain WROOM — would help here if
this direction is taken; note only original ESP32 silicon does Classic BT
at all, so S3/C3/C6 aren't options for whichever board ends up running
A2DP).

**Not decided as of this writing.** Whoever picks this up next should
choose between: (a) finish follower-mode + do the GPIO19 jumper repair
above, keeping the current single-S3-board architecture, or (b) pursue
the board-swap. Either is viable; (a) is far less work from here.
