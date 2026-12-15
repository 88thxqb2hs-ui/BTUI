/*
  BTUI Full Demo — every UI element

  Buttons, slider (horizontal and vertical), joystick,
  touchpad, terminal with UTF-8 text, rotations and resizing
  by id (setPos/setSize/setRot).

  HC-05 wiring: TXD -> D2, RXD -> D3 (through a voltage divider), 9600.
*/

#include <SoftwareSerial.h>
#include <BTUI.h>

SoftwareSerial btSerial(2, 3); // RX, TX
BTUI ui;

int speed = 128;
bool light = false;
float heading = 0; // heading from the touchpad
unsigned long lastTelemetry = 0;

void setup() {
  Serial.begin(115200);
  btSerial.begin(9600);

  ui.begin(btSerial);
  ui.setTitle("Full Demo");
  ui.setCols(4);

  // Row 0: speed slider
  ui.addSlider(10, "Speed", 0, 255, 128, 0, 0, 1, 4, BTUI_BLUE);

  // Rows 1-4: joystick and fire button
  ui.addJoystick(20, "Joystick", 1, 0, 4, 2, BTUI_PURPLE);
  ui.addButton(1, "FIRE", 1, 2, 4, 2, BTUI_RED);

  // Row 5: vertical slider (rotated 90°) and switch
  ui.addSlider(11, "Thrust", 0, 100, 50, 5, 0, 1, 1, BTUI_CYAN, 90);
  ui.addSwitch(30, "Light", 0, 5, 1, 1, 3, BTUI_AMBER);

  // Rows 6-7: touchpad and terminal
  ui.addTouchpad(60, "Touchpad", 6, 0, 2, 2, BTUI_CYAN);
  ui.addTerminal(50, "Log", 6, 2, 2, 2, BTUI_GREEN);

  // Label (the position can also be changed after creation: ui.setPos(40, 8, 0);)
  ui.addLabel(40, "Ready", 8, 0, 1, 4, BTUI_WHITE, 16);

  ui.sendUI();
  ui.terminalPrint(50, "System started");
}

void loop() {
  ui.loop();

  speed = (int)ui.sliderValue(10);
  light = ui.switchState(30);

  float jx, jy;
  ui.joystickValue(20, jx, jy);

  // Touchpad: offset since the last call → heading
  float pdx, pdy;
  if (ui.padDelta(60, pdx, pdy)) {
    heading += pdx * 180.0;
    if (heading > 360) heading -= 360;
    if (heading < 0) heading += 360;
  }

  if (ui.buttonClicked(1)) {
    ui.terminalPrint(50, "Pew-pew!");
  }

  // Telemetry once per second (multi-byte UTF-8 text)
  if (millis() - lastTelemetry > 1000) {
    lastTelemetry = millis();
    char buf[48];
    snprintf(buf, sizeof(buf), "Heading: %d deg, thrust: %d%%", (int)heading, (int)ui.sliderValue(11));
    ui.terminalPrint(50, buf);
    ui.updateText(40, light ? "Light: ON" : "Light: OFF");
  }
}
