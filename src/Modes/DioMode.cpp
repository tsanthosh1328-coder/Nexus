#include <Arduino.h>
#include "DioMode.h"
#include "../CommandLine.h"
#include "../PinUtils.h"

static int readPin(bool requireOutput = false) {
  int pin = PinUtils::readValidPin(requireOutput);
  if (pin == -1) return -1;
  if (!PinUtils::confirmRestrictedPin(pin)) return -1;
  return pin;
}

static int readInterval() {
  int val = CommandLine::readInt(1, 60000);
  if (val == -1) return -1;
  return val;
}

static int readDuty() {
  int val = CommandLine::readInt(0, 255);
  if (val == -1) return -1;
  return val;
}

static int readFreq() {
  int val = CommandLine::readInt(1, 40000);
  if (val == -1) return -1;
  return val;
}

static int promptState() {
  while (true) {
    Serial.print("State (HIGH/LOW): ");
    String line = CommandLine::readInput();
    if (CommandLine::isAbortCommand(line)) return -1;
    line.toLowerCase();
    line.trim();
    if (line == "high" || line == "h" || line == "1") return HIGH;
    if (line == "low" || line == "l" || line == "0") return LOW;
    Serial.println(F("Enter HIGH or LOW."));
  }
}

static int promptPinMode() {
  while (true) {
    Serial.print("Mode (INPUT/OUTPUT): ");
    String line = CommandLine::readInput();
    if (CommandLine::isAbortCommand(line)) return -1;
    line.toLowerCase();
    line.trim();
    if (line == "input") return INPUT;
    if (line == "output") return OUTPUT;
    Serial.println(F("Valid: INPUT, OUTPUT"));
  }
}

static void printDioHelp() {
  Serial.println(F("╔══════════════╦═══════════════════════════════╗"));
  Serial.println(F("║           NEXUS - DIO                        ║"));
  Serial.println(F("╠══════════════╬═══════════════════════════════╣"));
  Serial.println(F("║ read         ║ Read digital pin state        ║"));
  Serial.println(F("║ set          ║ Set digital pin HIGH/LOW      ║"));
  Serial.println(F("║ config       ║ Configure pin mode            ║"));
  Serial.println(F("║ pwm          ║ PWM output on pin             ║"));
  Serial.println(F("║ scan         ║ Scan all GPIO states          ║"));
  Serial.println(F("║ sniff        ║ Monitor pin changes           ║"));
  Serial.println(F("║ toggle       ║ Toggle pin at interval        ║"));
  Serial.println(F("║ pulse        ║ Generate a pulse              ║"));
  Serial.println(F("║ measure      ║ Measure frequency on pin      ║"));
  Serial.println(F("║ pullup       ║ Enable internal pull-up       ║"));
  Serial.println(F("║ pulldown     ║ Enable internal pull-down     ║"));
  Serial.println(F("║ reset        ║ Reset pin to INPUT            ║"));
  Serial.println(F("║ pins         ║ Show GPIO reference table     ║"));
  Serial.println(F("╚══════════════╩═══════════════════════════════╝"));
}

static void printPins() {
  Serial.println(F("╔══════════════╦═══════════════════════════════╗"));
  Serial.println(F("║           NEXUS - DIO PINS                   ║"));
  Serial.println(F("╠══════════════╬═══════════════════════════════╣"));
  Serial.println(F("║  RESTRICTED                                  ║"));
  Serial.println(F("╠══════════════╬═══════════════════════════════╣"));
  Serial.println(F("║ GPIO0        ║ Boot pin — use with caution   ║"));
  Serial.println(F("║ GPIO1        ║ UART TX — avoid               ║"));
  Serial.println(F("║ GPIO3        ║ UART RX — avoid               ║"));
  Serial.println(F("║ GPIO6-11     ║ Internal flash — never use    ║"));
  Serial.println(F("║ GPIO34-39    ║ Input only — no OUTPUT/PWM    ║"));
  Serial.println(F("╠══════════════╬═══════════════════════════════╣"));
  Serial.println(F("║  INVALID (DO NOT EXIST)                      ║"));
  Serial.println(F("╠══════════════╬═══════════════════════════════╣"));
  Serial.println(F("║ GPIO20, 24,  ║ Not present on ESP32 DevKit   ║"));
  Serial.println(F("║ 28, 29, 30,  ║                               ║"));
  Serial.println(F("║ 31           ║                               ║"));
  Serial.println(F("╠══════════════╬═══════════════════════════════╣"));
  Serial.println(F("║ All other unlisted GPIOs are safe for general║"));
  Serial.println(F("║ use.                                         ║"));
  Serial.println(F("╚══════════════╩═══════════════════════════════╝"));
}

static void cmdRead() {
  Serial.print(F("Pin number: "));
  int pin = readPin();
  if (pin == -1) return;

  int state = digitalRead(pin);
  Serial.print("GPIO");
  Serial.print(pin);
  Serial.print(": ");
  Serial.println(state == HIGH ? "HIGH" : "LOW");
}

static void cmdSet() {
  Serial.print(F("Pin number: "));
  int pin = readPin(true);
  if (pin == -1) return;

  int state = promptState();
  if (state == -1) return;

  pinMode(pin, OUTPUT);
  digitalWrite(pin, state);
  Serial.print("GPIO");
  Serial.print(pin);
  Serial.print(" set to ");
  Serial.println(state == HIGH ? "HIGH" : "LOW");
}

static void cmdConfig() {
  Serial.print(F("Pin number: "));
  int pin = readPin();
  if (pin == -1) return;

  int mode = promptPinMode();
  if (mode == -1) return;
  if (mode == OUTPUT && PinUtils::isInputOnlyPin(pin)) {
    Serial.print(F("Error: GPIO"));
    Serial.print(pin);
    Serial.println(F(" is input-only and cannot drive outputs or internal pulls."));
    return;
  }
  pinMode(pin, mode);

  Serial.print("GPIO");
  Serial.print(pin);
  Serial.print(" configured as ");
  Serial.println(mode == INPUT ? "INPUT" : "OUTPUT");
}

static void cmdPwm() {
  Serial.print(F("Pin number: "));
  int pin = readPin(true);
  if (pin == -1) return;

  Serial.print("Frequency (Hz): ");
  int freq = readFreq();
  if (freq == -1) return;

  Serial.print("Duty cycle (0-255): ");
  int duty = readDuty();
  if (duty == -1) return;

  ledcAttach(pin, freq, 8);
  ledcWrite(pin, duty);

  Serial.print("PWM on GPIO");
  Serial.print(pin);
  Serial.print(" at ");
  Serial.print(freq);
  Serial.print(" Hz, duty ");
  Serial.println(duty);
}

static void cmdScan() {
  int safePins[] = {0, 2, 4, 5, 12, 13, 14, 15, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33, 34, 35, 36, 39};
  const int COL1 = 14;
  const int COL2 = 12;
  const int COL3 = 28;

  Serial.println(F("╔══════════════╦════════════╦════════════════════════════╗"));
  Serial.println(F("║ PIN          ║ MODE       ║ STATE                      ║"));
  Serial.println(F("╠══════════════╬════════════╬════════════════════════════╣"));

  for (int i = 0; i < (int)(sizeof(safePins) / sizeof(safePins[0])); i++) {
    int pin = safePins[i];
    int state = digitalRead(pin);
    uint32_t enable = (pin < 32) ? REG_READ(GPIO_ENABLE_REG) : REG_READ(GPIO_ENABLE1_REG);
    int bit = (pin < 32) ? pin : (pin - 32);
    bool isOutput = (enable >> bit) & 1;

    String pinStr = "GPIO";
    if (pin < 10) pinStr += " ";
    pinStr += String(pin);
    Serial.print(F("║ "));
    Serial.print(pinStr);
    int pad = COL1 - 1 - pinStr.length();
    for (int j = 0; j < pad; j++) Serial.print(' ');
    Serial.print(F("║ "));

    const char* modeStr = isOutput ? "OUTPUT" : "INPUT";
    Serial.print(modeStr);
    pad = COL2 - 1 - strlen(modeStr);
    for (int j = 0; j < pad; j++) Serial.print(' ');
    Serial.print(F("║ "));

    const char* stateStr = (state == HIGH) ? "HIGH" : "LOW";
    Serial.print(stateStr);
    pad = COL3 - 1 - strlen(stateStr);
    for (int j = 0; j < pad; j++) Serial.print(' ');
    Serial.println(F("║"));
  }

  Serial.println(F("╚══════════════╩════════════╩════════════════════════════╝"));
}

static void cmdSniff() {
  Serial.print(F("Pin number: "));
  int pin = readPin();
  if (pin == -1) return;

  Serial.print("Sniffing GPIO");
  Serial.print(pin);
  Serial.println(". Press any key to stop.");

  int lastState = digitalRead(pin);
  Serial.print("0 ms - GPIO");
  Serial.print(pin);
  Serial.print(": ");
  Serial.println(lastState == HIGH ? "HIGH" : "LOW");

  while (true) {
    if (Serial.available()) {
      Serial.read();
      break;
    }
    int state = digitalRead(pin);
    if (state != lastState) {
      Serial.print(millis());
      Serial.print(" ms - GPIO");
      Serial.print(pin);
      Serial.print(": ");
      Serial.println(state == HIGH ? "HIGH" : "LOW");
      lastState = state;
    }
    delay(1);
  }
}

static void cmdToggle() {
  Serial.print(F("Pin number: "));
  int pin = readPin(true);
  if (pin == -1) return;

  Serial.print("Interval (ms): ");
  int interval = readInterval();
  if (interval == -1) return;

  pinMode(pin, OUTPUT);
  bool state = LOW;

  Serial.print("Toggling GPIO");
  Serial.print(pin);
  Serial.print(" every ");
  Serial.print(interval);
  Serial.println(" ms. Press any key to stop.");

  while (true) {
    if (Serial.available()) {
      Serial.read();
      break;
    }
    state = !state;
    digitalWrite(pin, state);
    Serial.print(millis());
    Serial.print(" ms - GPIO");
    Serial.print(pin);
    Serial.print(": ");
    Serial.println(state == HIGH ? "HIGH" : "LOW");
    delay(interval);
  }
}

static void cmdPulse() {
  Serial.print(F("Pin number: "));
  int pin = readPin(true);
  if (pin == -1) return;

  Serial.print("Duration (ms): ");
  int duration = readInterval();
  if (duration == -1) return;

  pinMode(pin, OUTPUT);
  digitalWrite(pin, HIGH);
  Serial.print("GPIO");
  Serial.print(pin);
  Serial.print(" HIGH for ");
  Serial.print(duration);
  Serial.println(" ms");
  delay(duration);
  digitalWrite(pin, LOW);
  Serial.print("GPIO");
  Serial.print(pin);
  Serial.println(" LOW — pulse complete.");
}

static volatile uint32_t edgeCount = 0;

static void IRAM_ATTR isrRising() {
  edgeCount = edgeCount + 1;
}

static void cmdMeasure() {
  Serial.print(F("Pin number: "));
  int pin = readPin();
  if (pin == -1) return;

  Serial.print("Measuring frequency on GPIO");
  Serial.println(pin);
  Serial.println("Press any key to stop.");

  bool stopped = false;
  while (!stopped) {
    noInterrupts();
    edgeCount = 0;
    interrupts();
    attachInterrupt(digitalPinToInterrupt(pin), isrRising, RISING);

    unsigned long start = millis();
    while (millis() - start < 1000) {
      if (Serial.available()) {
        Serial.read();
        stopped = true;
        break;
      }
      delay(10);
    }

    detachInterrupt(digitalPinToInterrupt(pin));
    if (stopped) break;

    noInterrupts();
    uint32_t count = edgeCount;
    interrupts();

    Serial.print(count);
    Serial.println(" Hz");
  }
}

static void cmdPullup() {
  Serial.print(F("Pin number: "));
  int pin = readPin(true);
  if (pin == -1) return;

  pinMode(pin, INPUT_PULLUP);
  Serial.print("GPIO");
  Serial.print(pin);
  Serial.println(" pull-up enabled.");
}

static void cmdPulldown() {
  Serial.print(F("Pin number: "));
  int pin = readPin(true);
  if (pin == -1) return;

  pinMode(pin, INPUT_PULLDOWN);
  Serial.print("GPIO");
  Serial.print(pin);
  Serial.println(" pull-down enabled.");
}

static void cmdReset() {
  Serial.print(F("Pin number: "));
  int pin = readPin();
  if (pin == -1) return;

  ledcDetach(pin);
  pinMode(pin, INPUT);
  Serial.print("GPIO");
  Serial.print(pin);
  Serial.println(" reset to INPUT.");
}

void DioMode::handle(const String& cmd) {
  String command = cmd;
  command.trim();

  if (command == "help") {
    printDioHelp();
  } else if (command == "read") {
    cmdRead();
  } else if (command == "set") {
    cmdSet();
  } else if (command == "config") {
    cmdConfig();
  } else if (command == "pwm") {
    cmdPwm();
  } else if (command == "scan") {
    cmdScan();
  } else if (command == "sniff") {
    cmdSniff();
  } else if (command == "toggle") {
    cmdToggle();
  } else if (command == "pulse") {
    cmdPulse();
  } else if (command == "measure") {
    cmdMeasure();
  } else if (command == "pullup") {
    cmdPullup();
  } else if (command == "pulldown") {
    cmdPulldown();
  } else if (command == "reset") {
    cmdReset();
  } else if (command == "pins") {
    printPins();
  } else {
    String upper = command;
    upper.toUpperCase();
    Serial.print("[DIO] ");
    Serial.print(upper);
    Serial.println(" — not implemented yet.");
  }
}
