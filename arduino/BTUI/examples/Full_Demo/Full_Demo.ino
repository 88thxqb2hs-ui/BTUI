/*
  BTUI Full Demo — все элементы интерфейса

  Кнопки, слайдер (горизонтальный и вертикальный), джойстик,
  тачпад, терминал с русским текстом, повороты и изменение
  размеров по id (setPos/setSize/setRot).

  Подключение HC-05: TXD -> D2, RXD -> D3 (через делитель), 9600.
*/

#include <SoftwareSerial.h>
#include <BTUI.h>

SoftwareSerial btSerial(2, 3); // RX, TX
BTUI ui;

int speed = 128;
bool light = false;
float heading = 0; // угол с тачпада
unsigned long lastTelemetry = 0;

void setup() {
  Serial.begin(115200);
  btSerial.begin(9600);

  ui.begin(btSerial);
  ui.setTitle("Полное демо");
  ui.setCols(4);

  // Строка 0: слайдер скорости
  ui.addSlider(10, "Скорость", 0, 255, 128, 0, 0, 1, 4, BTUI_BLUE);

  // Строки 1-4: джойстик и кнопка огня
  ui.addJoystick(20, "Джойстик", 1, 0, 4, 2, BTUI_PURPLE);
  ui.addButton(1, "ОГОНЬ", 1, 2, 4, 2, BTUI_RED);

  // Строка 5: вертикальный слайдер (поворот 90°) и переключатель
  ui.addSlider(11, "Тяга", 0, 100, 50, 5, 0, 1, 1, BTUI_CYAN, 90);
  ui.addSwitch(30, "Свет", 0, 5, 1, 1, 3, BTUI_AMBER);

  // Строки 6-7: тачпад и терминал
  ui.addTouchpad(60, "Тачпад", 6, 0, 2, 2, BTUI_CYAN);
  ui.addTerminal(50, "Журнал", 6, 2, 2, 2, BTUI_GREEN);

  // Подпись (позицию можно менять и после создания: ui.setPos(40, 8, 0);)
  ui.addLabel(40, "Готов", 8, 0, 1, 4, BTUI_WHITE, 16);

  ui.sendUI();
  ui.terminalPrint(50, "Система запущена");
}

void loop() {
  ui.loop();

  speed = (int)ui.sliderValue(10);
  light = ui.switchState(30);

  float jx, jy;
  ui.joystickValue(20, jx, jy);

  // Тачпад: смещение с прошлого вызова → курс
  float pdx, pdy;
  if (ui.padDelta(60, pdx, pdy)) {
    heading += pdx * 180.0;
    if (heading > 360) heading -= 360;
    if (heading < 0) heading += 360;
  }

  if (ui.buttonClicked(1)) {
    ui.terminalPrint(50, "Пиф-паф!");
  }

  // Телеметрия раз в секунду (кириллица в UTF-8)
  if (millis() - lastTelemetry > 1000) {
    lastTelemetry = millis();
    char buf[48];
    snprintf(buf, sizeof(buf), "Курс: %d град., тяга: %d%%", (int)heading, (int)ui.sliderValue(11));
    ui.terminalPrint(50, buf);
    ui.updateText(40, light ? "Свет: ВКЛ" : "Свет: ВЫКЛ");
  }
}
