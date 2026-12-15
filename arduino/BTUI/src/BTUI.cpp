#include "BTUI.h"

// ---------------- helpers ----------------

int BTUI::findWidget(uint8_t id) {
  for (uint8_t i = 0; i < _n; i++)
    if (_w[i].id == id) return i;
  return -1;
}

void BTUI::printJsonString(const char* s) {
  _s->print('"');
  for (const char* p = s; *p; p++) {
    char c = *p;
    if (c == '"' || c == '\\') { _s->print('\\'); _s->print(c); }
    else if ((uint8_t)c < 0x20) { _s->print(' '); } // непечатаемые — пробел
    else _s->print(c);
  }
  _s->print('"');
}

void BTUI::printColor(btui_color_t c) {
  char buf[9];
  snprintf(buf, sizeof(buf), "#%06lX", (unsigned long)(c & 0xFFFFFFUL));
  _s->print(buf);
}

// ---------------- setup ----------------

void BTUI::begin(Stream& transport) {
  _s = &transport;
  _n = 0;
  for (uint8_t i = 0; i < BTUI_MAX_WIDGETS; i++) {
    _slider[i] = 0; _joyX[i] = 0; _joyY[i] = 0;
    _padDx[i] = 0;  _padDy[i] = 0;
  }
  _len = 0;
}

BTUIWidget& BTUI::addButton(uint8_t id, const char* label, int8_t row, int8_t col,
                            int8_t rowspan, int8_t colspan, btui_color_t color, uint8_t rot) {
  if (_n >= BTUI_MAX_WIDGETS) return _w[0];
  BTUIWidget& w = _w[_n++];
  w.kind = BTUI_BTN; w.id = id; w.label = label;
  w.row = row; w.col = col; w.rowspan = rowspan; w.colspan = colspan;
  w.color = color; w.rot = rot;
  return w;
}

BTUIWidget& BTUI::addSlider(uint8_t id, const char* label, int16_t minv, int16_t maxv,
                            int16_t value, int8_t row, int8_t col,
                            int8_t rowspan, int8_t colspan, btui_color_t color, uint8_t rot) {
  if (_n >= BTUI_MAX_WIDGETS) return _w[0];
  BTUIWidget& w = _w[_n++];
  w.kind = BTUI_SLD; w.id = id; w.label = label;
  w.minv = minv; w.maxv = maxv; w.val = value;
  w.row = row; w.col = col; w.rowspan = rowspan; w.colspan = colspan;
  w.color = color; w.rot = rot;
  if (id < BTUI_MAX_WIDGETS) _slider[id % BTUI_MAX_WIDGETS] = value;
  return w;
}

BTUIWidget& BTUI::addJoystick(uint8_t id, const char* label, int8_t row, int8_t col,
                              int8_t rowspan, int8_t colspan, btui_color_t color, uint8_t rot) {
  if (_n >= BTUI_MAX_WIDGETS) return _w[0];
  BTUIWidget& w = _w[_n++];
  w.kind = BTUI_JOY; w.id = id; w.label = label;
  w.row = row; w.col = col; w.rowspan = rowspan; w.colspan = colspan;
  w.color = color; w.rot = rot;
  return w;
}

BTUIWidget& BTUI::addLabel(uint8_t id, const char* text, int8_t row, int8_t col,
                           int8_t rowspan, int8_t colspan, btui_color_t color, uint8_t size, uint8_t rot) {
  if (_n >= BTUI_MAX_WIDGETS) return _w[0];
  BTUIWidget& w = _w[_n++];
  w.kind = BTUI_LBL; w.id = id; w.text = text; w.label = text;
  w.row = row; w.col = col; w.rowspan = rowspan; w.colspan = colspan;
  w.color = color; w.rot = rot; w.size = size;
  return w;
}

BTUIWidget& BTUI::addSwitch(uint8_t id, const char* label, uint8_t on, int8_t row, int8_t col,
                            int8_t rowspan, int8_t colspan, btui_color_t color, uint8_t rot) {
  if (_n >= BTUI_MAX_WIDGETS) return _w[0];
  BTUIWidget& w = _w[_n++];
  w.kind = BTUI_SW; w.id = id; w.label = label; w.val = on ? 1 : 0;
  w.row = row; w.col = col; w.rowspan = rowspan; w.colspan = colspan;
  w.color = color; w.rot = rot;
  return w;
}

// --- изменение виджета по id ---
void BTUI::setPos(uint8_t id, int8_t row, int8_t col) {
  int i = findWidget(id);
  if (i >= 0) { _w[i].row = row; _w[i].col = col; }
}

void BTUI::setSize(uint8_t id, int8_t rowspan, int8_t colspan) {
  int i = findWidget(id);
  if (i >= 0) { _w[i].rowspan = rowspan; _w[i].colspan = colspan; }
}

void BTUI::setRot(uint8_t id, uint8_t deg) {
  deg %= 360;
  if (deg != 90 && deg != 180 && deg != 270) deg = 0;
  int i = findWidget(id);
  if (i >= 0) _w[i].rot = deg;
}

BTUIWidget& BTUI::addTouchpad(uint8_t id, const char* label, int8_t row, int8_t col,
                              int8_t rowspan, int8_t colspan, btui_color_t color, uint8_t rot) {
  if (_n >= BTUI_MAX_WIDGETS) return _w[0];
  BTUIWidget& w = _w[_n++];
  w.kind = BTUI_PAD; w.id = id; w.label = label;
  w.row = row; w.col = col; w.rowspan = rowspan; w.colspan = colspan;
  w.color = color; w.rot = rot;
  return w;
}

BTUIWidget& BTUI::addTerminal(uint8_t id, const char* label, int8_t row, int8_t col,
                              int8_t rowspan, int8_t colspan, btui_color_t color, uint8_t size, uint8_t rot) {
  if (_n >= BTUI_MAX_WIDGETS) return _w[0];
  BTUIWidget& w = _w[_n++];
  w.kind = BTUI_TERM; w.id = id; w.label = label;
  w.row = row; w.col = col; w.rowspan = rowspan; w.colspan = colspan;
  w.color = color; w.size = size; w.rot = rot;
  return w;
}

// ---------------- sendUI ----------------

void BTUI::sendUI() {
  if (!_s) return;
  _s->print(F("{\"t\":\"ui\",\"title\":\""));
  // title без экранирования спецсимволов (упрощённо)
  _s->print(_title);
  _s->print(F("\",\"dark\":"));
  _s->print(_dark);
  _s->print(F(",\"cols\":"));
  _s->print(_cols);
  _s->print(F(",\"w\":["));
  for (uint8_t i = 0; i < _n; i++) {
    BTUIWidget& w = _w[i];
    if (i) _s->print(',');
    _s->print(F("{\"k\":\""));
    switch (w.kind) {
      case BTUI_BTN: _s->print(F("btn")); break;
      case BTUI_SLD: _s->print(F("sld")); break;
      case BTUI_JOY: _s->print(F("joy")); break;
      case BTUI_LBL: _s->print(F("lbl")); break;
      case BTUI_SW:  _s->print(F("sw"));  break;
      case BTUI_PAD: _s->print(F("pad")); break;
      case BTUI_TERM:_s->print(F("term")); break;
    }
    _s->print(F("\",\"id\":"));
    _s->print(w.id);
    _s->print(F(",\"label\":"));
    printJsonString(w.label);
    _s->print(F(",\"r\":"));    _s->print(w.row);
    _s->print(F(",\"c\":"));    _s->print(w.col);
    _s->print(F(",\"rs\":"));   _s->print(w.rowspan);
    _s->print(F(",\"cs\":"));   _s->print(w.colspan);
    _s->print(F(",\"color\":\""));
    printColor(w.color);
    _s->print('"');
    if (w.rot) {
      _s->print(F(",\"rot\":"));
      _s->print(w.rot);
    }
    if (w.kind == BTUI_SLD) {
      _s->print(F(",\"min\":")); _s->print(w.minv);
      _s->print(F(",\"max\":")); _s->print(w.maxv);
      _s->print(F(",\"val\":")); _s->print(w.val);
    }
    if (w.kind == BTUI_SW) {
      _s->print(F(",\"val\":")); _s->print(w.val);
    }
    if (w.kind == BTUI_LBL) {
      _s->print(F(",\"text\":"));
      printJsonString(w.text);
      _s->print(F(",\"size\":")); _s->print(w.size);
    }
    _s->print('}');
  }
  _s->print(F("]}\n"));
}

// ---------------- update ----------------

void BTUI::update(uint8_t id, float value) {
  if (!_s) return;
  int i = findWidget(id);
  if (i >= 0) _w[i].val = (int16_t)value;
  _s->print(F("{\"t\":\"upd\",\"id\":"));
  _s->print(id);
  _s->print(F(",\"v\":"));
  _s->print(value, 3);
  _s->print(F("}\n"));
}

void BTUI::updateText(uint8_t id, const char* text) {
  if (!_s) return;
  int i = findWidget(id);
  if (i >= 0) { _w[i].text = text; _w[i].label = text; }
  _s->print(F("{\"t\":\"upd\",\"id\":"));
  _s->print(id);
  _s->print(F(",\"text\":"));
  printJsonString(text);
  _s->print(F("}\n"));
}

void BTUI::terminalPrint(uint8_t id, const char* text) {
  if (!_s) return;
  _s->print(F("{\"t\":\"log\",\"id\":"));
  _s->print(id);
  _s->print(F(",\"text\":"));
  printJsonString(text);
  _s->print(F("}\n"));
}

bool BTUI::padDelta(uint8_t id, float& dx, float& dy) {
  int i = findWidget(id);
  if (i < 0) { dx = 0; dy = 0; return false; }
  dx = _padDx[i]; dy = _padDy[i];
  _padDx[i] = 0; _padDy[i] = 0;
  return (dx != 0.0f || dy != 0.0f);
}

bool BTUI::connected() {
  return _s != nullptr;
}

// ---------------- приём событий ----------------

// поиск значения ключа: jsonGet(line, "id", buf, size) -> true если найдено
static bool jsonGet(const char* s, const char* key, char* out, size_t maxLen) {
  char pat[16];
  snprintf(pat, sizeof(pat), "\"%s\"", key);
  const char* p = strstr(s, pat);
  if (!p) return false;
  p += strlen(pat);
  while (*p == ' ') p++;
  if (*p != ':') return false;
  p++;
  while (*p == ' ') p++;
  size_t i = 0;
  if (*p == '"') {
    p++;
    while (*p && *p != '"' && i + 1 < maxLen) {
      if (*p == '\\' && p[1]) p++;
      out[i++] = *p++;
    }
  } else {
    while (*p && *p != ',' && *p != '}' && i + 1 < maxLen) out[i++] = *p++;
  }
  out[i] = 0;
  return true;
}

void BTUI::handleLine(const char* line) {
  // {"t":"ev","id":1,"a":"tap","v":42,"x":0.5,"y":-0.3}
  char t[8], a[8];
  if (!jsonGet(line, "t", t, sizeof(t))) return;
  if (strcmp(t, "hello") == 0) { sendUI(); return; }
  if (strcmp(t, "ev") != 0) return;

  char idbuf[8];
  if (!jsonGet(line, "id", idbuf, sizeof(idbuf))) return;
  uint8_t id = (uint8_t)atoi(idbuf);
  if (!jsonGet(line, "a", a, sizeof(a))) return;
  char vbuf[16], xbuf[16], ybuf[16];
  float v = jsonGet(line, "v", vbuf, sizeof(vbuf)) ? atof(vbuf) : 0;
  float x = jsonGet(line, "x", xbuf, sizeof(xbuf)) ? atof(xbuf) : 0;
  float y = jsonGet(line, "y", ybuf, sizeof(ybuf)) ? atof(ybuf) : 0;
  char dxbuf[16], dybuf[16];
  float dx = jsonGet(line, "dx", dxbuf, sizeof(dxbuf)) ? atof(dxbuf) : 0;
  float dy = jsonGet(line, "dy", dybuf, sizeof(dybuf)) ? atof(dybuf) : 0;

  int i = findWidget(id);
  if (i < 0) return;
  BTUIWidget& w = _w[i];

  if (strcmp(a, "down") == 0 && w.kind == BTUI_BTN) {
    _downMask |= (1UL << (id & 31));
  } else if (strcmp(a, "up") == 0 && w.kind == BTUI_BTN) {
    _downMask &= ~(1UL << (id & 31));
  } else if (strcmp(a, "tap") == 0 && w.kind == BTUI_BTN) {
    _clickMask |= (1UL << (id & 31));
    if (_btnCb) _btnCb(id);
  } else if (strcmp(a, "set") == 0) {
    if (w.kind == BTUI_SLD) {
      w.val = (int16_t)v;
      if (id < BTUI_MAX_WIDGETS) _slider[id % BTUI_MAX_WIDGETS] = (int16_t)v;
      if (_valCb) _valCb(id, v);
    } else if (w.kind == BTUI_SW) {
      w.val = (v > 0.5f) ? 1 : 0;
      if (_valCb) _valCb(id, w.val);
    }
  } else if (strcmp(a, "move") == 0 && w.kind == BTUI_JOY) {
    _joyX[i] = x; _joyY[i] = y;
    if (_joyCb) _joyCb(id, x, y);
  } else if (strcmp(a, "pad") == 0 && w.kind == BTUI_PAD) {
    _padDx[i] += dx; _padDy[i] += dy;
  } else if (strcmp(a, "home") == 0 && w.kind == BTUI_JOY) {
    _joyX[i] = 0; _joyY[i] = 0;
    if (_joyCb) _joyCb(id, 0, 0);
  }
}

void BTUI::loop() {
  if (!_s) return;
  while (_s->available()) {
    char c = (char)_s->read();
    if (c == '\n') {
      _line[_len] = 0;
      if (_len > 0) handleLine(_line);
      _len = 0;
    } else if (c != '\r') {
      if (_len < BTUI_LINE_BUF - 1) _line[_len++] = c;
      else _len = 0; // переполнение — сбрасываем строку
    }
  }
}

// ---------------- опрос ----------------

bool BTUI::buttonDown(uint8_t id) {
  return (_downMask >> (id & 31)) & 1UL;
}

bool BTUI::buttonClicked(uint8_t id) {
  uint32_t m = 1UL << (id & 31);
  if (_clickMask & m) { _clickMask &= ~m; return true; }
  return false;
}

float BTUI::sliderValue(uint8_t id) {
  int i = findWidget(id);
  if (i >= 0) return (float)_w[i].val;
  return 0;
}

void BTUI::joystickValue(uint8_t id, float& x, float& y) {
  int i = findWidget(id);
  if (i >= 0) { x = _joyX[i]; y = _joyY[i]; }
  else { x = 0; y = 0; }
}

bool BTUI::switchState(uint8_t id) {
  int i = findWidget(id);
  return (i >= 0) && _w[i].val != 0;
}
