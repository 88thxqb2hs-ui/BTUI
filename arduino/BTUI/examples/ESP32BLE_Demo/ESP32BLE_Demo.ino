/*
  BTUI Demo — ESP32 (BLE, Nordic UART Service)

  Nothing extra to install: the BLE library ships with the ESP32 core
  for the Arduino IDE.

  In the app: "BLE" tab -> Scan -> BTUI-ESP32 -> Connect.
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
  pinMode(2, OUTPUT); // built-in ESP32 LED

  ble.begin("BTUI-ESP32"); // the name the phone will see
  ui.begin(ble);

  ui.setTitle("ESP32 BLE");
  ui.setCols(4);

  ui.addButton(1, "LED ON",  0, 0, 1, 2, BTUI_GREEN);
  ui.addButton(2, "LED OFF", 0, 2, 1, 2, BTUI_RED);
  ui.addSlider(10, "PWM", 0, 255, 100, 1, 0, 1, 4, BTUI_BLUE);
  ui.addJoystick(20, "Motion", 2, 0, 4, 2, BTUI_CYAN);
  ui.addSwitch(30, "Blink", 0, 2, 2, 1, 2, BTUI_PURPLE);
  ui.addLabel(40, "Waiting...", 6, 0, 1, 4, BTUI_WHITE, 16);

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
  // jx/jy are in the -1..1 range — use them to drive something

  if (ui.switchState(30) && millis() - lastBlink > (unsigned long)(520 - speed)) {
    lastBlink = millis();
    ledState = !ledState;
    digitalWrite(2, ledState);
  }
}
