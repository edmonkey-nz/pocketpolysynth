#include "ui/keyboard.h"
#include "ui/panel.h"
#include "ui/widgets/button.h"
#include "ui/render.h"
#include <string.h>

namespace {

// ── Layout constants ─────────────────────────────────────────
constexpr int16_t MARGIN = 13;
constexpr int16_t GAP    = 6;
constexpr int16_t KEY_W  = 72;
constexpr int16_t KEY_H  = 52;

constexpr int16_t FIELD_Y = 20;
constexpr int16_t FIELD_H = 50;

constexpr int16_t ROW1_Y  = 92;
constexpr int16_t ROW1_X0 = MARGIN;
constexpr int16_t ROW2_Y  = ROW1_Y + KEY_H + GAP;
constexpr int16_t ROW2_X0 = ROW1_X0 + KEY_W / 2;
constexpr int16_t ROW3_Y  = ROW2_Y + KEY_H + GAP;
constexpr int16_t ROW3_X0 = ROW2_X0 + KEY_W / 2;
constexpr int16_t ROW3_BKSP_X = ROW3_X0 + 7 * (KEY_W + GAP);
constexpr int16_t ROW3_BKSP_W = SCREEN_W - MARGIN - ROW3_BKSP_X;
constexpr int16_t ROW4_Y = ROW3_Y + KEY_H + GAP;

constexpr int16_t TOGGLE_W = 100;
constexpr int16_t CANCEL_W = 110;
constexpr int16_t OK_W     = 110;
constexpr int16_t SPACE_X  = MARGIN + TOGGLE_W + GAP;
constexpr int16_t SPACE_W  = SCREEN_W - 2 * MARGIN - TOGGLE_W - CANCEL_W - OK_W - 3 * GAP;
constexpr int16_t CANCEL_X = SPACE_X + SPACE_W + GAP;
constexpr int16_t OK_X     = CANCEL_X + CANCEL_W + GAP;

constexpr int16_t MAX_TEXT = 23;

constexpr int16_t kx(int16_t x0, uint8_t i) { return x0 + i * (KEY_W + GAP); }

// No shift key — uppercase-only letters, matching typical hardware-synth
// patch-naming UX. Symbol layout is restricted to filename-safe
// characters, since typed text becomes an SD filename (CLAUDE.md §9).
const char* const ROW1_LETTERS = "QWERTYUIOP";
const char* const ROW2_LETTERS = "ASDFGHJKL";
const char* const ROW3_LETTERS = "ZXCVBNM";
const char* const ROW1_SYMBOLS = "1234567890";
const char* const ROW2_SYMBOLS = "-_.,!()@#";
const char* const ROW3_SYMBOLS = "$%&+=~'";

class KeyboardImpl : public Panel {
public:
    KeyboardImpl();

    void init() override;
    void doOpen(const char* initialText, keyboard::DoneCB cb, void* ctx);
    bool active() const { return _active; }
    void renderModal();
    void handleTouch(int16_t x, int16_t y, bool justPressed, bool justReleased);

private:
    void applyGlyphs();
    void insertChar(char c);
    void backspaceChar();
    void toggleMode();
    void close(bool accepted);
    void drawTextField();

    static void onKey(const char* label, bool down, void* ctx);

    Button _row1[10];
    Button _row2[9];
    Button _row3[7];
    Button _backspace;
    Button _toggle;
    Button _space;
    Button _cancel;
    Button _ok;

    bool _active = false;
    bool _needsFullRedraw = false;
    bool _symbolMode = false;
    bool _textDirty = true;
    char _text[MAX_TEXT + 1] = {};
    uint8_t _len = 0;

    keyboard::DoneCB _cb = nullptr;
    void* _ctx = nullptr;
};

KeyboardImpl::KeyboardImpl()
    : _row1{
          Button(kx(ROW1_X0, 0), ROW1_Y, KEY_W, KEY_H, "Q", true),
          Button(kx(ROW1_X0, 1), ROW1_Y, KEY_W, KEY_H, "W", true),
          Button(kx(ROW1_X0, 2), ROW1_Y, KEY_W, KEY_H, "E", true),
          Button(kx(ROW1_X0, 3), ROW1_Y, KEY_W, KEY_H, "R", true),
          Button(kx(ROW1_X0, 4), ROW1_Y, KEY_W, KEY_H, "T", true),
          Button(kx(ROW1_X0, 5), ROW1_Y, KEY_W, KEY_H, "Y", true),
          Button(kx(ROW1_X0, 6), ROW1_Y, KEY_W, KEY_H, "U", true),
          Button(kx(ROW1_X0, 7), ROW1_Y, KEY_W, KEY_H, "I", true),
          Button(kx(ROW1_X0, 8), ROW1_Y, KEY_W, KEY_H, "O", true),
          Button(kx(ROW1_X0, 9), ROW1_Y, KEY_W, KEY_H, "P", true),
      },
      _row2{
          Button(kx(ROW2_X0, 0), ROW2_Y, KEY_W, KEY_H, "A", true),
          Button(kx(ROW2_X0, 1), ROW2_Y, KEY_W, KEY_H, "S", true),
          Button(kx(ROW2_X0, 2), ROW2_Y, KEY_W, KEY_H, "D", true),
          Button(kx(ROW2_X0, 3), ROW2_Y, KEY_W, KEY_H, "F", true),
          Button(kx(ROW2_X0, 4), ROW2_Y, KEY_W, KEY_H, "G", true),
          Button(kx(ROW2_X0, 5), ROW2_Y, KEY_W, KEY_H, "H", true),
          Button(kx(ROW2_X0, 6), ROW2_Y, KEY_W, KEY_H, "J", true),
          Button(kx(ROW2_X0, 7), ROW2_Y, KEY_W, KEY_H, "K", true),
          Button(kx(ROW2_X0, 8), ROW2_Y, KEY_W, KEY_H, "L", true),
      },
      _row3{
          Button(kx(ROW3_X0, 0), ROW3_Y, KEY_W, KEY_H, "Z", true),
          Button(kx(ROW3_X0, 1), ROW3_Y, KEY_W, KEY_H, "X", true),
          Button(kx(ROW3_X0, 2), ROW3_Y, KEY_W, KEY_H, "C", true),
          Button(kx(ROW3_X0, 3), ROW3_Y, KEY_W, KEY_H, "V", true),
          Button(kx(ROW3_X0, 4), ROW3_Y, KEY_W, KEY_H, "B", true),
          Button(kx(ROW3_X0, 5), ROW3_Y, KEY_W, KEY_H, "N", true),
          Button(kx(ROW3_X0, 6), ROW3_Y, KEY_W, KEY_H, "M", true),
      },
      _backspace(ROW3_BKSP_X, ROW3_Y, ROW3_BKSP_W, KEY_H, "BKSP", true),
      _toggle(MARGIN, ROW4_Y, TOGGLE_W, KEY_H, "123", true),
      _space(SPACE_X, ROW4_Y, SPACE_W, KEY_H, "SPACE", true),
      _cancel(CANCEL_X, ROW4_Y, CANCEL_W, KEY_H, "CANCEL", true),
      _ok(OK_X, ROW4_Y, OK_W, KEY_H, "OK", true) {
}

void KeyboardImpl::init() {
    for (auto& b : _row1) addWidget(&b);
    for (auto& b : _row2) addWidget(&b);
    for (auto& b : _row3) addWidget(&b);
    addWidget(&_backspace);
    addWidget(&_toggle);
    addWidget(&_space);
    addWidget(&_cancel);
    addWidget(&_ok);

    for (auto& b : _row1) b.onPress(onKey, this);
    for (auto& b : _row2) b.onPress(onKey, this);
    for (auto& b : _row3) b.onPress(onKey, this);
    _backspace.onPress(onKey, this);
    _toggle.onPress(onKey, this);
    _space.onPress(onKey, this);
    _cancel.onPress(onKey, this);
    _ok.onPress(onKey, this);
}

void KeyboardImpl::doOpen(const char* initialText, keyboard::DoneCB cb, void* ctx) {
    strncpy(_text, initialText ? initialText : "", MAX_TEXT);
    _text[MAX_TEXT] = '\0';
    _len = strlen(_text);
    _symbolMode = false;
    applyGlyphs();
    _toggle.setLabel("123");
    _cb = cb;
    _ctx = ctx;
    _active = true;
    _needsFullRedraw = true;
    _textDirty = true;
}

void KeyboardImpl::applyGlyphs() {
    const char* r1 = _symbolMode ? ROW1_SYMBOLS : ROW1_LETTERS;
    const char* r2 = _symbolMode ? ROW2_SYMBOLS : ROW2_LETTERS;
    const char* r3 = _symbolMode ? ROW3_SYMBOLS : ROW3_LETTERS;
    char label[2] = {0, 0};
    for (uint8_t i = 0; i < 10; i++) { label[0] = r1[i]; _row1[i].setLabel(label); }
    for (uint8_t i = 0; i < 9;  i++) { label[0] = r2[i]; _row2[i].setLabel(label); }
    for (uint8_t i = 0; i < 7;  i++) { label[0] = r3[i]; _row3[i].setLabel(label); }
}

void KeyboardImpl::insertChar(char c) {
    if (_len >= MAX_TEXT) return;
    _text[_len++] = c;
    _text[_len] = '\0';
    _textDirty = true;
}

void KeyboardImpl::backspaceChar() {
    if (_len == 0) return;
    _text[--_len] = '\0';
    _textDirty = true;
}

void KeyboardImpl::toggleMode() {
    _symbolMode = !_symbolMode;
    applyGlyphs();
    _toggle.setLabel(_symbolMode ? "ABC" : "123");
}

void KeyboardImpl::close(bool accepted) {
    _active = false;
    keyboard::DoneCB cb = _cb;
    void* ctx = _ctx;
    _cb = nullptr;
    _ctx = nullptr;
    if (cb) cb(_text, accepted, ctx);
}

void KeyboardImpl::onKey(const char* label, bool down, void* ctx) {
    if (!down) return; // act on press, ignore the release edge
    auto* self = static_cast<KeyboardImpl*>(ctx);

    if (strcmp(label, "SPACE") == 0) { self->insertChar(' '); return; }
    if (strcmp(label, "BKSP") == 0)  { self->backspaceChar(); return; }
    if (strcmp(label, "123") == 0 || strcmp(label, "ABC") == 0) { self->toggleMode(); return; }
    if (strcmp(label, "OK") == 0)     { self->close(true); return; }
    if (strcmp(label, "CANCEL") == 0) { self->close(false); return; }

    self->insertChar(label[0]);
}

void KeyboardImpl::drawTextField() {
    lcd.fillRoundRect(MARGIN, FIELD_Y, SCREEN_W - 2 * MARGIN, FIELD_H, 8, ui::COLOR_BORDER);
    lcd.fillRoundRect(MARGIN + 3, FIELD_Y + 3, SCREEN_W - 2 * MARGIN - 6, FIELD_H - 6, 6, ui::COLOR_SURFACE);
    lcd.setFont(&fonts::FreeSans12pt7b);
    lcd.setTextDatum(lgfx::middle_left);
    lcd.setTextColor(ui::COLOR_FG, ui::COLOR_SURFACE);
    lcd.drawString(_text, MARGIN + 16, FIELD_Y + FIELD_H / 2);
}

void KeyboardImpl::renderModal() {
    if (!_active) return;
    if (_needsFullRedraw) {
        lcd.fillRect(0, 0, SCREEN_W, SCREEN_H, ui::COLOR_BG);
        drawTextField();
        Panel::render(true);
        _needsFullRedraw = false;
        _textDirty = false;
    } else {
        if (_textDirty) {
            drawTextField();
            _textDirty = false;
        }
        Panel::render(false);
    }
}

void KeyboardImpl::handleTouch(int16_t x, int16_t y, bool justPressed, bool justReleased) {
    if (!_active) return;
    Panel::onTouch(x, y, justPressed, justReleased);
}

KeyboardImpl g_kb;

} // namespace

namespace keyboard {

void init() { g_kb.init(); }

void open(const char* initialText, DoneCB cb, void* ctx) {
    g_kb.doOpen(initialText, cb, ctx);
}

bool isActive() { return g_kb.active(); }

void render() { g_kb.renderModal(); }

void onTouch(int16_t x, int16_t y, bool justPressed, bool justReleased) {
    g_kb.handleTouch(x, y, justPressed, justReleased);
}

} // namespace keyboard
