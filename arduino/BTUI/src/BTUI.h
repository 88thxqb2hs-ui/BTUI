/*
  BTUI — библиотека Bluetooth-интерфейсов для Arduino / ESP32.
  Вы описываете интерфейс (кнопки, слайдеры, джойстик, подписи, переключатели)
  прямо в коде, а Android-приложение BTUI Remote по Bluetooth строит его
  и отправляет нажатия обратно на плату.

  Транспорт: любой Stream (HardwareSerial / SoftwareSerial для HC-05/HC-06)
  или BTUI_BLETransport (ESP32 BLE) — см. примеры.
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

// ---------- Цвета (0xRRGGBB) ----------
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

// ---------- Виджеты ----------
enum BTUIKind : uint8_t {
  BTUI_BTN = 0,
  BTUI_SLD,
  BTUI_JOY,
  BTUI_LBL,
  BTUI_SW,
  BTUI_PAD,   // тачпад: относительные смещения dx/dy
  BTUI_TERM   // окно терминала: строки текста с платы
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
  // поворот элемента: 0, 90, 180, 270 градусов
  uint8_t     rot     = 0;
};

// ---------- Событие от приложения ----------
struct BTUIEvent {
  uint8_t id;
  char    action[8];  // "down","up","tap","set","move","home"
  float   v;          // значение (слайдер, переключатель)
  float   x, y;       // джойстик, -1..1
};

// Callback-и (опционально)
typedef void (*BTUIButtonCb)(uint8_t id);
typedef void (*BTUIValueCb)(uint8_t id, float value);
typedef void (*BTUIJoyCb)(uint8_t id, float x, float y);

class BTUI {
public:
  // transport — любой Stream: Serial, SoftwareSerial, BTUI_BLETransport ...
  void begin(Stream& transport);

  // --- настройка интерфейса (до sendUI) ---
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

  // Отправить описание интерфейса в приложение
  void sendUI();

  // --- изменение уже добавленного виджета по id ---
  void setPos (uint8_t id, int8_t row, int8_t col);            // позиция
  void setSize(uint8_t id, int8_t rowspan, int8_t colspan);    // размер (в ячейках)
  void setRot (uint8_t id, uint8_t deg);                       // поворот 0/90/180/270

  // Вызывать в loop() — принимает события от приложения
  void loop();

  // --- опрос состояния ---
  bool  buttonDown(uint8_t id);                 // удерживается ли кнопка
  bool  buttonClicked(uint8_t id);              // было нажатие (сбрасывается)
  float sliderValue(uint8_t id);                // текущее значение слайдера
  void  joystickValue(uint8_t id, float &x, float &y); // -1..1
  bool  switchState(uint8_t id);                // вкл/выкл

  // --- callbacks ---
  void onButton (BTUIButtonCb cb) { _btnCb  = cb; }  // нажатие (tap)
  void onSlider (BTUIValueCb  cb) { _valCb  = cb; }  // слайдер/переключатель
  void onJoystick(BTUIJoyCb   cb) { _joyCb  = cb; }  // движение джойстика

  // --- отправка данных в приложение ---
  void update(uint8_t id, float value);                 // обновить слайдер/переключатель
  void updateText(uint8_t id, const char* text);        // обновить текст подписи
  void terminalPrint(uint8_t id, const char* text);     // строка в окно терминала
  bool padDelta(uint8_t id, float &dx, float &dy);      // смещение на тачпаде с прошлого вызова
  bool connected();                                     // транспорт жив (true, если Stream)
  Stream& stream() { return *_s; }

private:
  Stream* _s = nullptr;
  BTUIWidget _w[BTUI_MAX_WIDGETS];
  uint8_t _n = 0;
  const char* _title = "BTUI";
  uint8_t _cols = 4;
  uint8_t _dark = 1;

  // состояние из событий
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
