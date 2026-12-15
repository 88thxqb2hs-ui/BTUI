# BTUI Kit

[![Arduino](https://img.shields.io/badge/Arduino-ESP32%20%7C%20AVR-00979D)](https://www.arduino.cc/)
[![Android](https://img.shields.io/badge/Android-8.0%2B-3DDC84)](https://developer.android.com/)

A Bluetooth UI toolkit for Arduino and ESP32 boards. You describe the interface
in code, and a phone renders it as a real touchscreen control panel.

Two parts:

1. **`BTUI` library for Arduino/ESP32** — the interface (buttons, sliders,
   joystick, touchpad, terminal, switches, labels) is described right in code,
   with colors, labels, position, size and rotation for every element.
2. **`BTUI Remote` Android app** — connects over Bluetooth, receives the
   interface description from the board, renders it and sends touches back.

Both link types are supported:

- **HC-05 / HC-06** — classic Bluetooth (SPP), the board behaves like a COM port;
- **ESP32 (BLE)** — built-in Bluetooth over Nordic UART Service (NUS).

Repository: <https://github.com/88thxqb2hs-ui/BTUI>

## Layout

```
BTUI/
├── BTUI-library.zip           # library, ready to install in the Arduino IDE
├── BTUI-Remote-release.apk    # app (signed release)
├── BTUI-Remote-debug.apk      # debug build
├── arduino/BTUI/              # library sources
│   ├── src/BTUI.h, BTUI.cpp   # core: widgets, protocol, events
│   ├── src/BTUI_BLETransport.h  # BLE transport for ESP32
│   └── examples/              # HC05_Demo, ESP32BLE_Demo, Full_Demo
└── android/                   # Android Studio project (Kotlin + Compose)
```

Ready-made files: install `BTUI-library.zip` as a ZIP library and
`BTUI-Remote-release.apk` on your phone.

## Quick start

### Board

1. Install `BTUI-library.zip`: Sketch → Include Library → Add .ZIP Library…
2. Open an example: `File → Examples → BTUI → HC05_Demo` (HC-05) or
   `ESP32BLE_Demo` (ESP32). `Full_Demo` shows every widget at once.
3. Upload the sketch to the board.

**Wiring HC-05 to UNO/Nano:** VCC→5V, GND→GND, TXD→pin 2 (sketch RX), RXD→pin 3
through a voltage divider (1k + 2k), baud rate 9600.

### Phone

1. Install `BTUI-Remote-release.apk` and turn Bluetooth on.
2. In the app (there is a **RU/EN** switch in the header):
   - **BLE (ESP32)**: BLE tab → "Scan BLE" → `BTUI-ESP32` → Connect.
   - **SPP (HC-05)**: pair the module in Android settings first (PIN `1234`/`0000`),
     then the SPP tab → device → Connect.

Once connected, the app sends `{"t":"hello"}` to the board, the board replies
with the interface description — and it appears on the screen.

## Describing the interface

```cpp
#include <SoftwareSerial.h>
#include <BTUI.h>

SoftwareSerial btSerial(2, 3); // RX, TX
BTUI ui;

void setup() {
  ui.begin(btSerial);          // HC-05; for ESP32: ble.begin("Name"); ui.begin(ble);
  ui.setTitle("Demo robot");
  ui.setCols(4);               // grid: 4 columns

  // id, label, row, col, rowspan, colspan, color, [rotation]
  ui.addButton(1, "Forward", 0, 0, 2, 2, BTUI_GREEN);
  // + min, max, value
  ui.addSlider(10, "Speed", 0, 255, 128, 4, 0, 1, 4, BTUI_BLUE);
  // vertical slider — rotate by 90°
  ui.addSlider(11, "Thrust", 0, 255, 100, 5, 2, 1, 1, BTUI_CYAN, 90);
  ui.addJoystick(20, "Camera", 5, 0, 4, 2, BTUI_PURPLE);
  ui.addSwitch(30, "Light", 0, 5, 3, 1, 2, BTUI_AMBER);
  ui.addLabel(40, "Ready", 6, 0, 1, 4, BTUI_WHITE, 18);
  // touchpad — relative dx/dy offsets
  ui.addTouchpad(60, "Touchpad", 7, 0, 2, 2, BTUI_CYAN);
  // terminal window — text lines from the board (UTF-8, any language works)
  ui.addTerminal(50, "Log", 7, 2, 2, 2, BTUI_GREEN);

  ui.sendUI();
}

void loop() {
  ui.loop();                                  // receive events — every cycle!

  if (ui.buttonDown(1))    { /* Forward */ }  // button is held
  if (ui.buttonClicked(1)) { /* click */   }  // one-shot tap
  int  speed = ui.sliderValue(10);            // 0..255
  float x, y; ui.joystickValue(20, x, y);     // -1..1 (up = +1)
  if (ui.switchState(30)) { /* on */      }

  float dx, dy;
  if (ui.padDelta(60, dx, dy)) {              // movement on the touchpad
    heading += dx * 90;  pitch -= dy * 90;
  }

  ui.update(10, speed);                       // push a value to the app
  ui.updateText(40, "Driving!");              // change a label (any UTF-8 text)
  ui.terminalPrint(50, "Connected");          // a line in the terminal
}
```

Colors: `BTUI_RED, BTUI_GREEN, BTUI_BLUE, BTUI_AMBER, BTUI_PURPLE, BTUI_CYAN,
BTUI_PINK, BTUI_GRAY, BTUI_WHITE, BTUI_ORANGE` or your own `BTUI_COLOR(0x22C55E)`.

Callbacks (optional): `ui.onButton(...)`, `ui.onSlider(...)`, `ui.onJoystick(...)`.

### Position, size, rotation

- Position and size are set right in `add*`: `row, col` is the grid coordinate,
  `rowspan, colspan` is the size in cells.
- The last argument of every `add*` is rotation: `0 / 90 / 180 / 270`
  (vertical slider = `rot = 90`).
- Change them after creation:

```cpp
ui.setPos(1, 2, 3);    // move the widget with id=1
ui.setSize(1, 2, 4);   // size: 2 cells high, 4 wide
ui.setRot(20, 90);     // rotate by 90°
```

### ID rules

- Any number 1–255, unique per widget.
- For buttons prefer 1–31 (pressed flags are stored as bits).
- It helps to group them: buttons 1–9, sliders 10–19, joysticks 20–29,
  switches 30–39, labels 40–49, terminals 50–59, touchpads 60–69.

## Protocol (JSON lines, `\n` separated, UTF-8 text)

Board → app:

- `{"t":"ui","title":"...","dark":1,"cols":4,"w":[{"k":"btn|sld|joy|lbl|sw|pad|term","id":1,"label":"...","r":0,"c":0,"rs":1,"cs":2,"color":"#22C55E","rot":0,"min":0,"max":255,"val":128,"text":"...","size":16}]}`
- `{"t":"upd","id":10,"v":42}` — slider/switch value
- `{"t":"upd","id":40,"text":"Driving!"}` — label text
- `{"t":"log","id":50,"text":"line"}` — a line for the terminal window

App → board:

- `{"t":"hello"}` — request the interface on connect
- `{"t":"ev","id":1,"a":"down|up|tap"}` — buttons
- `{"t":"ev","id":10,"a":"set","v":128}` — slider/switch
- `{"t":"ev","id":20,"a":"move","x":0.32,"y":-0.77}` / `"a":"home"` — joystick
- `{"t":"ev","id":60,"a":"pad","dx":0.02,"dy":-0.05}` — touchpad (fractions of the pad width)

Limits: up to 16 widgets (`BTUI_MAX_WIDGETS`), labels are string literals
(stored as pointers), slider/joystick/touchpad events are rate-limited
(20 per second) so SoftwareSerial at 9600 is not flooded.
Non-ASCII text in `updateText`/`terminalPrint` takes 2 bytes per character
(UTF-8) — send long strings at most a couple of times per second.

## Building the Android app

Open the `android/` folder in Android Studio → Run. The release build is signed
with `android/app/btui-release.keystore` (password `btui2024`, alias `btui`) —
keep that file: without it updates will not install over the old version.
