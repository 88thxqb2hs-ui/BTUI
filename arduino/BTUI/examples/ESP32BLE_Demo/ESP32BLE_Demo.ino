/*
  BTUI Demo — ESP32 (BLE, Nordic UART Service)

  Ничего дополнительно устанавливать не нужно: BLE-библиотека встроена
  в ядро ESP32 для Arduino IDE.

  В приложении: вкладка "BLE" -> Скан -> BTUI-ESP32 -> Подключить.
*/

#include <BTUI.h>
#include <BTUI_BLETransport.h>

BTUI_BLETransport ble;
BTUI ui;

int speed = 100;
unsigned long lastBlink = 0;
bool ledState = false;

void setup() {
  Serial.begin(115200);
  pinMode(2, OUTPUT); // встроенный светодиод ESP32

  ble.begin("BTUI-ESP32"); // имя, которое увидит телефон
  ui.begin(ble);

  ui.setTitle("ESP32 BLE");
  ui.setCols(4);

  ui.addButton(1, "LED ON",  0, 0, 1, 2, BTUI_GREEN);
  ui.addButton(2, "LED OFF", 0, 2, 1, 2, BTUI_RED);
  ui.addSlider(10, "PWM", 0, 255, 100, 1, 0, 1, 4, BTUI_BLUE);
  ui.addJoystick(20, "Движение", 2, 0, 4, 2, BTUI_CYAN);
  ui.addSwitch(30, "Мигать", 0, 2, 2, 1, 2, BTUI_PURPLE);
  ui.addLabel(40, "Ожидание...", 6, 0, 1, 4, BTUI_WHITE, 16);

  ui.onButton([](uint8_t id) {
    if (id == 1) { digitalWrite(2, HIGH); ui.updateText(40, "LED: ON"); }
    if (id == 2) { digitalWrite(2, LOW);  ui.updateText(40, "LED: OFF"); }
  });

  ui.sendUI();
}

void loop() {
  ui.loop();

  speed = (int)ui.sliderValue(10);
  float jx, jy;
  ui.joystickValue(20, jx, jy);
  // jx/jy в диапазоне -1..1 — управляем чем-нибудь

  if (ui.switchState(30) && millis() - lastBlink > (unsigned long)(520 - speed)) {
    lastBlink = millis();
    ledState = !ledState;
    digitalWrite(2, ledState);
  }
}
