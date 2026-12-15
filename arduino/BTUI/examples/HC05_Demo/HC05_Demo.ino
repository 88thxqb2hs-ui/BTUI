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

  ui.setTitle("3D Платформер");
  ui.setCols(6); // Сетка 6 колонок для удобного геймпада

  // Левая часть экрана: Джойстик бега (строка 0, кол 0, размер 3x2)
  ui.addJoystick(20, "Бег", 0, 0, 3, 2, BTUI_CYAN);

  // Центр: Вертикальный слайдер силы прыжка (поворот 90 градусов)
  ui.addSlider(10, "Прыжок", 10, 25, 15, 0, 2, 3, 1, BTUI_AMBER, 90);

  // Правая часть: Тачпад для обзора камерой + Кнопка прыжка
  ui.addTouchpad(60, "Камера", 0, 3, 2, 3, BTUI_PURPLE);
  ui.addButton(1, "ПРЫЖОК", 2, 3, 1, 3, BTUI_GREEN);

  // Нижняя панель: Счёт, Переключатель темы и Терминал событий
  ui.addLabel(40, "Кристаллы: 0", 3, 0, 1, 3, BTUI_WHITE, 16);
  ui.addSwitch(30, "Ночь", 0, 3, 4, 1, 2, BTUI_BLUE);
  ui.addTerminal(50, "Игровой лог", 4, 0, 2, 6, BTUI_GREEN);

  ui.sendUI();
  ui.terminalPrint(50, "Контроллер готов!");
}

void loop() {
  ui.loop();

  // 1. Читаем джойстик, кнопку, слайдер и переключатель
  ui.joystickValue(20, joyX, joyY);
  jumpPressed = ui.buttonDown(1);
  jumpPower = ui.sliderValue(10);
  nightMode = ui.switchState(30);

  // 2. Накапливаем смещение тачпада (камеры) до момента отправки в ПК
  float dx, dy;
  if (ui.padDelta(60, dx, dy)) {
    camDX += dx;
    camDY += dy;
  }

  // 3. Читаем обратную связь от игры (Processing -> Arduino -> Телефон)
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      handleGameEvent(pcBuffer);
      pcBuffer = "";
    } else if (c != '\r') {
      pcBuffer += c;
    }
  }

  // 4. Отправляем состояние геймпада в Processing (30 раз/сек)
  if (millis() - lastSendToPC >= 33) {
    lastSendToPC = millis();

    Serial.print(joyX, 2); Serial.print(",");
    Serial.print(joyY, 2); Serial.print(",");
    Serial.print(jumpPressed ? 1 : 0); Serial.print(",");
    Serial.print(camDX, 3); Serial.print(",");
    Serial.print(camDY, 3); Serial.print(",");
    Serial.print(jumpPower); Serial.print(",");
    Serial.println(nightMode ? 1 : 0);

    // Сбрасываем дельту тачпада после отправки
    camDX = 0;
    camDY = 0;
  }
}

// Обработка событий от Processing
void handleGameEvent(String msg) {
  if (msg.startsWith("SCORE:")) {
    String val = msg.substring(6);
    String lbl = "Кристаллы: " + val;
    ui.updateText(40, lbl.c_str());
    ui.terminalPrint(50, "Собран кристалл!");
  } else if (msg == "FALL") {
    ui.terminalPrint(50, "Падение в бездну!");
    ui.updateText(40, "Кристаллы: 0");
  } else if (msg == "WIN") {
    ui.terminalPrint(50, "УРОВЕНЬ ПРОЙДЕН!");
  }
}
