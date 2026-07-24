#pragma once
#include "ui/panel.h"
#include "ui/widgets/knob.h"

// FX tab: echo/delay (time, feedback, level) and reverb level, bundled on
// one tab since there's room (CLAUDE.md-external ask: "bundle functions
// if space on each tab"). Wired to AMY's per-bus effects (bus 0).
class FxPanel : public Panel {
public:
    FxPanel();

    void init() override;
    void drawChrome() override;

private:
    static void onEchoTimeChange(const char* label, float v, void* ctx);
    static void onEchoFeedbackChange(const char* label, float v, void* ctx);
    static void onEchoLevelChange(const char* label, float v, void* ctx);
    static void onReverbLevelChange(const char* label, float v, void* ctx);

    Knob _echoTime;
    Knob _echoFeedback;
    Knob _echoLevel;
    Knob _reverbLevel;
};
