#include "ui/panels/fx_panel.h"
#include "audio/amy_engine.h"
#include "ui/render.h"

FxPanel::FxPanel()
    : _echoTime    (ui::PAGE_MARGIN,                   70, 64, "TIME",    10.0f, 750.0f, 300.0f),
      _echoFeedback(ui::PAGE_MARGIN + ui::KNOB_PITCH,     70, 64, "FEEDBACK", 0.0f, 1.0f, 0.3f),
      _echoLevel   (ui::PAGE_MARGIN + ui::KNOB_PITCH * 2, 70, 64, "ECHO LVL", 0.0f, 1.0f, 0.0f),
      _reverbLevel (ui::PAGE_MARGIN + ui::KNOB_PITCH * 3, 70, 64, "REVERB",  0.0f, 1.0f, 0.0f) {
}

void FxPanel::init() {
    addWidget(&_echoTime);
    addWidget(&_echoFeedback);
    addWidget(&_echoLevel);
    addWidget(&_reverbLevel);

    _echoTime.onChange(onEchoTimeChange, this);
    _echoFeedback.onChange(onEchoFeedbackChange, this);
    _echoLevel.onChange(onEchoLevelChange, this);
    _reverbLevel.onChange(onReverbLevelChange, this);

    amy_engine::setEchoTime(_echoTime.value());
    amy_engine::setEchoFeedback(_echoFeedback.value());
    amy_engine::setEchoLevel(_echoLevel.value());
    amy_engine::setReverbLevel(_reverbLevel.value());

    _echoTime.registerParam("fx.echoTime");
    _echoFeedback.registerParam("fx.echoFeedback");
    _echoLevel.registerParam("fx.echoLevel");
    _reverbLevel.registerParam("fx.reverbLevel");
}

void FxPanel::drawChrome() {
}

void FxPanel::onEchoTimeChange(const char* label, float v, void* ctx) {
    amy_engine::setEchoTime(v);
}

void FxPanel::onEchoFeedbackChange(const char* label, float v, void* ctx) {
    amy_engine::setEchoFeedback(v);
}

void FxPanel::onEchoLevelChange(const char* label, float v, void* ctx) {
    amy_engine::setEchoLevel(v);
}

void FxPanel::onReverbLevelChange(const char* label, float v, void* ctx) {
    amy_engine::setReverbLevel(v);
}
