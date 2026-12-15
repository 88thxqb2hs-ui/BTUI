/*
  BTUI — Bluetooth UI library for Arduino / ESP32.
  You describe the interface (buttons, sliders, joystick, labels, switches)
  right in code, and the BTUI Remote Android app builds it over Bluetooth
  and sends touches back to the board.

  Transport: any Stream (HardwareSerial / SoftwareSerial for HC-05/HC-06)
  or BTUI_BLETransport (ESP32 BLE) — see the examples.
*/
#ifndef BTUI_H
#define BTUI_H

#include <Arduino.h>

#ifndef BTUI_MAX_WIDGETS
#define BTUI_MAX_WIDGETS 16
#endif

#ifndef BTUI_LINE_BUF
#define BTUI_LINE_BUF 96
#endif

// ---------- Colors (0xRRGGBB) ----------
typedef uint32_t btui_color_t;

#define BTUI_RED     0xEF4444UL
#define BTUI_GREEN   0x22C55EUL
#define BTUI_BLUE    0x3B82F6UL
#define BTUI_AMBER   0xF59E0BUL
#define BTUI_PURPLE  0x8B5CF6UL
#define BTUI_CYAN    0x06B6D4UL
#define BTUI_PINK    0xEC4899UL
#define BTUI_GRAY    0x6B7280UL
#define BTUI_WHITE   0xF8FAFCUL
#define BTUI_ORANGE  0xF97316UL
#define BTUI_COLOR(hex) ((uint32_t)(hex))

// ---------- Widgets ----------
enum BTUIKind : uint8_t {
  BTUI_BTN = 0,
  BTUI_SLD,
  BTUI_JOY,
  BTUI_LBL,
  BTUI_SW,
  BTUI_PAD,   // touchpad: relative dx/dy offsets
  BTUI_TERM   // terminal window: text lines from the board
};

struct BTUIWidget {
  uint8_t     kind    = BTUI_BTN;
  uint8_t     id      = 0;
  const char* label   = "";
  int8_t      row     = 0,  col = 0;
  int8_t      rowspan = 1,  colspan = 1;
  btui_color_t color  = BTUI_BLUE;
  // slider
  int16_t     minv    = 0, maxv = 100, val = 0;
  // label
  const char* text    = "";
  uint8_t     size    = 16;
  // widget rotation: 0, 90, 180, 270 degrees
  uint8_t     rot     = 0;
};

// ---------- Event from the app ----------
struct BTUIEvent {
  uint8_t id;
  char    action[8];  // "down","up","tap","set","move","home"
  float   v;          // value (slider, switch)
  float   x, y;       // joystick, -1..1
};

// Callbacks (optional)
typedef void (*BTUIButtonCb)(uint8_t id);
typedef void (*BTUIValueCb)(uint8_t id, float value);
typedef void (*BTUIJoyCb)(uint8_t id, float x, float y);

class BTUI {
public:
  // transport — any Stream: Serial, SoftwareSerial, BTUI_BLETransport ...
  void begin(Stream& transport);

  // --- UI setup (before sendUI) ---
  void setTitle(const char* title)      { _title = title; }
  void setCols(uint8_t cols)            { _cols = cols; }
  void setTheme(uint8_t dark)           { _dark = dark; }

  BTUIWidget& addButton  (uint8_t id, const char* label,
                          int8_t row, int8_t col,
                          int8_t rowspan = 1, int8_t colspan = 1,
                          btui_color_t color = BTUI_BLUE, uint8_t rot = 0);
  BTUIWidget& addSlider  (uint8_t id, const char* label,
                          int16_t minv, int16_t maxv, int16_t value,
                          int8_t row, int8_t col,
                          int8_t rowspan = 1, int8_t colspan = 2,
                          btui_color_t color = BTUI_BLUE, uint8_t rot = 0);
  BTUIWidget& addJoystick(uint8_t id, const char* label,
                          int8_t row, int8_t col,
                          int8_t rowspan = 2, int8_t colspan = 2,
                          btui_color_t color = BTUI_RED, uint8_t rot = 0);
  BTUIWidget& addLabel   (uint8_t id, const char* text,
                          int8_t row, int8_t col,
                          int8_t rowspan = 1, int8_t colspan = 2,
                          btui_color_t color = BTUI_WHITE, uint8_t size = 16, uint8_t rot = 0);
  BTUIWidget& addSwitch  (uint8_t id, const char* label, uint8_t on,
                          int8_t row, int8_t col,
                          int8_t rowspan = 1, int8_t colspan = 2,
                          btui_color_t color = BTUI_AMBER, uint8_t rot = 0);
  BTUIWidget& addTouchpad(uint8_t id, const char* label,
                          int8_t row, int8_t col,
                          int8_t rowspan = 2, int8_t colspan = 2,
                          btui_color_t color = BTUI_CYAN, uint8_t rot = 0);
  BTUIWidget& addTerminal(uint8_t id, const char* label,
                          int8_t row, int8_t col,
                          int8_t rowspan = 2, int8_t colspan = 4,
                          btui_color_t color = BTUI_GREEN, uint8_t size = 12, uint8_t rot = 0);

  // Send the UI description to the app
  void sendUI();

  // --- change an already added widget by id ---
  void setPos (uint8_t id, int8_t row, int8_t col);            // position
  void setSize(uint8_t id, int8_t rowspan, int8_t colspan);    // size (in cells)
  void setRot (uint8_t id, uint8_t deg);                       // rotation 0/90/180/270

  // Call in loop() — receives events from the app
  void loop();

  // --- state polling ---
  bool  buttonDown(uint8_t id);                 // is the button held down
  bool  buttonClicked(uint8_t id);              // a tap happened (auto-reset)
  float sliderValue(uint8_t id);                // current slider value
  void  joystickValue(uint8_t id, float &x, float &y); // -1..1
  bool  switchState(uint8_t id);                // on/off

  // --- callbacks ---
  void onButton (BTUIButtonCb cb) { _btnCb  = cb; }  // tap
  void onSlider (BTUIValueCb  cb) { _valCb  = cb; }  // slider/switch
  void onJoystick(BTUIJoyCb   cb) { _joyCb  = cb; }  // joystick movement

  // --- sending data to the app ---
  void update(uint8_t id, float value);                 // update a slider/switch
  void updateText(uint8_t id, const char* text);        // update label text
  void terminalPrint(uint8_t id, const char* text);     // a line in the terminal window
  bool padDelta(uint8_t id, float &dx, float &dy);      // touchpad offset since the last call
  bool connected();                                     // transport is alive (true if Stream)
  Stream& stream() { return *_s; }

private:
  Stream* _s = nullptr;
  BTUIWidget _w[BTUI_MAX_WIDGETS];
  uint8_t _n = 0;
  const char* _title = "BTUI";
  uint8_t _cols = 4;
  uint8_t _dark = 1;

  // state derived from events
  uint32_t _downMask = 0, _clickMask = 0;
  int16_t  _slider[BTUI_MAX_WIDGETS];
  float    _joyX[BTUI_MAX_WIDGETS], _joyY[BTUI_MAX_WIDGETS];
  float    _padDx[BTUI_MAX_WIDGETS], _padDy[BTUI_MAX_WIDGETS];

  BTUIButtonCb _btnCb = nullptr;
  BTUIValueCb  _valCb = nullptr;
  BTUIJoyCb    _joyCb = nullptr;

  char _line[BTUI_LINE_BUF];
  uint8_t _len = 0;

  int  findWidget(uint8_t id);
  void handleLine(const char* line);
  void printJsonString(const char* s);
  void printColor(btui_color_t c);
};

#endif // BTUI_H
