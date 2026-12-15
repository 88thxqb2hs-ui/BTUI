#include <SoftwareSerial.h>
#include <BTUI.h>

SoftwareSerial btSerial(2, 3); // RX = 2, TX = 3
BTUI ui;

float joyX = 0, joyY = 0;
float camDX = 0, camDY = 0;
bool jumpPressed = false;
int jumpPower = 15;
bool nightMode = false;

unsigned long lastSendToPC = 0;
String pcBuffer = "";

void setup() {
  Serial.begin(115200);
  btSerial.begin(9600);
  ui.begin(btSerial);

  ui.setTitle("3D Platformer");
  ui.setCols(6); // 6-column grid for a comfortable gamepad

  // Left side: run joystick (row 0, col 0, size 3x2)
  ui.addJoystick(20, "Run", 0, 0, 3, 2, BTUI_CYAN);

  // Center: vertical jump power slider (rotated 90 degrees)
  ui.addSlider(10, "Jump", 10, 25, 15, 0, 2, 3, 1, BTUI_AMBER, 90);

  // Right side: touchpad for camera look + jump button
  ui.addTouchpad(60, "Camera", 0, 3, 2, 3, BTUI_PURPLE);
  ui.addButton(1, "JUMP", 2, 3, 1, 3, BTUI_GREEN);

  // Bottom bar: score, theme switch and event terminal
  ui.addLabel(40, "Crystals: 0", 3, 0, 1, 3, BTUI_WHITE, 16);
  ui.addSwitch(30, "Night", 0, 3, 4, 1, 2, BTUI_BLUE);
  ui.addTerminal(50, "Game log", 4, 0, 2, 6, BTUI_GREEN);

  ui.sendUI();
  ui.terminalPrint(50, "Controller ready!");
}

void loop() {
  ui.loop();

  // 1. Read joystick, button, slider and switch
  ui.joystickValue(20, joyX, joyY);
  jumpPressed = ui.buttonDown(1);
  jumpPower = ui.sliderValue(10);
  nightMode = ui.switchState(30);

  // 2. Accumulate touchpad (camera) offsets until they are sent to the PC
  float dx, dy;
  if (ui.padDelta(60, dx, dy)) {
    camDX += dx;
    camDY += dy;
  }

  // 3. Read feedback from the game (Processing -> Arduino -> phone)
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      handleGameEvent(pcBuffer);
      pcBuffer = "";
    } else if (c != '\r') {
      pcBuffer += c;
    }
  }

  // 4. Send gamepad state to Processing (30 times per second)
  if (millis() - lastSendToPC >= 33) {
    lastSendToPC = millis();

    Serial.print(joyX, 2); Serial.print(",");
    Serial.print(joyY, 2); Serial.print(",");
    Serial.print(jumpPressed ? 1 : 0); Serial.print(",");
    Serial.print(camDX, 3); Serial.print(",");
    Serial.print(camDY, 3); Serial.print(",");
    Serial.print(jumpPower); Serial.print(",");
    Serial.println(nightMode ? 1 : 0);

    // Reset the touchpad delta after sending
    camDX = 0;
    camDY = 0;
  }
}

// Handle events from Processing
void handleGameEvent(String msg) {
  if (msg.startsWith("SCORE:")) {
    String val = msg.substring(6);
    String lbl = "Crystals: " + val;
    ui.updateText(40, lbl.c_str());
    ui.terminalPrint(50, "Crystal collected!");
  } else if (msg == "FALL") {
    ui.terminalPrint(50, "Fell into the void!");
    ui.updateText(40, "Crystals: 0");
  } else if (msg == "WIN") {
    ui.terminalPrint(50, "LEVEL COMPLETE!");
  }
}
