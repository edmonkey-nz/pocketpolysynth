#include "core/app.h"
#include "core/arpeggiator.h"
#include "core/sequencer.h"
#include "hardware/touch.h"
#include "ui/tab_bar.h"
#include "ui/keyboard.h"
#include "ui/panels/synth_panel.h"
#include "ui/panels/fx_panel.h"
#include "ui/panels/seq_panel.h"
#include "ui/panels/patch_panel.h"
#include "ui/panels/settings_panel.h"

namespace {
TabBar tabBar;
SynthPanel synthPanel; // merged OSC+FILTER+ENV+LFO+ARP+VOICE — one dense screen
FxPanel fxPanel;
SeqPanel seqPanel;
PatchPanel patchPanel;
SettingsPanel settingsPanel;
bool wasKeyboardActive = false;
}

namespace app {

void init() {
    keyboard::init();
    arpeggiator::init();
    sequencer::init();
    tabBar.addTab("SYNTH", &synthPanel);
    tabBar.addTab("FX", &fxPanel);
    tabBar.addTab("SEQ", &seqPanel);
    tabBar.addTab("PATCH", &patchPanel);
    // SETTINGS added last — its MIDI MAPPING section builds its param
    // list from param_registry, which only has everything in it once
    // every other panel above has already registered its own params.
    tabBar.addTab("SETTINGS", &settingsPanel);
    tabBar.begin();
}

void update() {
    const TouchState& t = touch::state();
    bool kbActive = keyboard::isActive();

    if (kbActive) {
        keyboard::onTouch(t.x, t.y, t.justPressed, t.justReleased);
        keyboard::render();
    } else {
        if (wasKeyboardActive) {
            // Modal just closed and drew over the whole screen — the tab
            // bar/panel don't know that, so force a full repaint.
            tabBar.forceRedraw();
        }
        tabBar.onTouch(t.x, t.y, t.justPressed, t.justReleased);
        tabBar.update();
    }

    wasKeyboardActive = kbActive;
    arpeggiator::tick();
    sequencer::tick(); // keeps playing across tab switches, not just on SEQ tab
}

} // namespace app
