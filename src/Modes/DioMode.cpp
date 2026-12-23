#include <Arduino.h>
#include "DioMode.h"
#include "I2cMode.h"
#include "SpiMode.h"
#include "UartMode.h"
#include "../CommandLine.h"
#include "../Platform/PlatformHal.h"

static int lastPwmPin = -1;

static int readPin(bool requireOutput = false) {
  return PlatformHal::readPin(requireOutput);
}

static int readInterval() {
  return CommandLine::readInt(1, 60000);
}

static int readDuty() {
  return CommandLine::readInt(0, 255);
}

static int readFreq() {
  return CommandLine::readInt(1, 40000);
}

static int promptState() {
  while (true) {
    Serial.print(F("State (HIGH/LOW): "));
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
    Serial.print(F("Mode (INPUT/OUTPUT): "));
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
  Serial.println(F("║ hiz          ║ Tri-state all active bus pins ║"));
  Serial.println(F("║ pins         ║ Show GPIO reference table     ║"));
  Serial.println(F("╚══════════════╩═══════════════════════════════╝"));
}

static void cmdRead() {
  Serial.print(F("Pin: "));
  int pin = readPin();
  if (pin == -1) return;

  int state = digitalRead(pin);
  Serial.print(PlatformHal::pinName(pin));
  Serial.print(F(": "));
  Serial.println(state == HIGH ? "HIGH" : "LOW");
}

static void cmdSet() {
  Serial.print(F("Pin: "));
  int pin = readPin(true);
  if (pin == -1) return;

  int state = promptState();
  if (state == -1) return;

  pinMode(pin, OUTPUT);
  digitalWrite(pin, state);
  Serial.print(PlatformHal::pinName(pin));
  Serial.print(F(" set to "));
  Serial.println(state == HIGH ? "HIGH" : "LOW");
}

static void cmdConfig() {
  Serial.print(F("Pin: "));
  int pin = readPin();
  if (pin == -1) return;

  int mode = promptPinMode();
  if (mode == -1) return;
  if (mode == OUTPUT && PlatformHal::isInputOnlyPin(pin)) {
    Serial.print(F("Error: "));
    Serial.print(PlatformHal::pinName(pin));
    Serial.println(F(" is input-only and cannot drive outputs or internal pulls."));
    return;
  }
  pinMode(pin, mode);

  Serial.print(PlatformHal::pinName(pin));
  Serial.print(F(" configured as "));
  Serial.println(mode == INPUT ? "INPUT" : "OUTPUT");
}

static void cmdPwm() {
  Serial.print(F("Pin: "));
  int pin = readPin(true);
  if (pin == -1) return;

  Serial.print(F("Frequency (Hz): "));
  int freq = readFreq();
  if (freq == -1) return;

  Serial.print(F("Duty cycle (0-255): "));
  int duty = readDuty();
  if (duty == -1) return;

  PlatformHal::pwmStart(pin, freq, duty);
  lastPwmPin = pin;

  Serial.print(F("PWM on "));
  Serial.print(PlatformHal::pinName(pin));
  Serial.print(F(" at "));
  Serial.print(freq);
  Serial.print(F(" Hz, duty "));
  Serial.println(duty);
}

static void cmdScan() {
  size_t count = 0;
  const int* pins = PlatformHal::scanPins(count);
  const int COL1 = 14;
  const int COL2 = 12;
  const int COL3 = 28;

  Serial.println(F("╔══════════════╦════════════╦════════════════════════════╗"));
  Serial.println(F("║ PIN          ║ MODE       ║ STATE                      ║"));
  Serial.println(F("╠══════════════╬════════════╬════════════════════════════╣"));

  for (size_t i = 0; i < count; i++) {
    int pin = pins[i];
    int state = digitalRead(pin);
    bool isOutput = PlatformHal::isPinOutput(pin);

    String pinStr = PlatformHal::pinName(pin);
    Serial.print(F("║ "));
    Serial.print(pinStr);
    for (int j = pinStr.length(); j < COL1 - 1; j++) Serial.print(' ');
    Serial.print(F("║ "));

    const char* modeStr = isOutput ? "OUTPUT" : "INPUT";
    Serial.print(modeStr);
    for (int j = strlen(modeStr); j < COL2 - 1; j++) Serial.print(' ');
    Serial.print(F("║ "));

    const char* stateStr = (state == HIGH) ? "HIGH" : "LOW";
    Serial.print(stateStr);
    for (int j = strlen(stateStr); j < COL3 - 1; j++) Serial.print(' ');
    Serial.println(F("║"));
  }

  Serial.println(F("╚══════════════╩════════════╩════════════════════════════╝"));
}

static void cmdSniff() {
  Serial.print(F("Pin: "));
  int pin = readPin();
  if (pin == -1) return;

  String name = PlatformHal::pinName(pin);
  Serial.print(F("Sniffing "));
  Serial.print(name);
  Serial.println(F(". Press any key to stop."));

  int lastState = digitalRead(pin);
  Serial.print(F("0 ms - "));
  Serial.print(name);
  Serial.print(F(": "));
  Serial.println(lastState == HIGH ? "HIGH" : "LOW");

  while (true) {
    if (Serial.available()) {
      Serial.read();
      break;
    }
    int state = digitalRead(pin);
    if (state != lastState) {
      Serial.print(millis());
      Serial.print(F(" ms - "));
      Serial.print(name);
      Serial.print(F(": "));
      Serial.println(state == HIGH ? "HIGH" : "LOW");
      lastState = state;
    }
    delay(1);
  }
}

static void cmdToggle() {
  Serial.print(F("Pin: "));
  int pin = readPin(true);
  if (pin == -1) return;

  Serial.print(F("Interval (ms): "));
  int interval = readInterval();
  if (interval == -1) return;

  pinMode(pin, OUTPUT);
  bool state = LOW;
  String name = PlatformHal::pinName(pin);

  Serial.print(F("Toggling "));
  Serial.print(name);
  Serial.print(F(" every "));
  Serial.print(interval);
  Serial.println(F(" ms. Press any key to stop."));

  while (true) {
    if (Serial.available()) {
      Serial.read();
      break;
    }
    state = !state;
    digitalWrite(pin, state);
    Serial.print(millis());
    Serial.print(F(" ms - "));
    Serial.print(name);
    Serial.print(F(": "));
    Serial.println(state == HIGH ? "HIGH" : "LOW");
    delay(interval);
  }
}

static void cmdPulse() {
  Serial.print(F("Pin: "));
  int pin = readPin(true);
  if (pin == -1) return;

  Serial.print(F("Duration (ms): "));
  int duration = readInterval();
  if (duration == -1) return;

  String name = PlatformHal::pinName(pin);
  pinMode(pin, OUTPUT);
  digitalWrite(pin, HIGH);
  Serial.print(name);
  Serial.print(F(" HIGH for "));
  Serial.print(duration);
  Serial.println(F(" ms"));
  delay(duration);
  digitalWrite(pin, LOW);
  Serial.print(name);
  Serial.println(F(" LOW — pulse complete."));
}

static volatile uint32_t edgeCount = 0;

static void IRAM_ATTR isrRising() {
  edgeCount = edgeCount + 1;
}

static void cmdMeasure() {
  Serial.print(F("Pin: "));
  int pin = readPin();
  if (pin == -1) return;

  int irq = digitalPinToInterrupt(pin);
  if (irq == NOT_AN_INTERRUPT) {
    Serial.print(F("Error: "));
    Serial.print(PlatformHal::pinName(pin));
    Serial.println(F(" does not support interrupts."));
    return;
  }

  Serial.print(F("Measuring frequency on "));
  Serial.println(PlatformHal::pinName(pin));
  Serial.println(F("Press any key to stop."));

  bool stopped = false;
  while (!stopped) {
    noInterrupts();
    edgeCount = 0;
    interrupts();
    attachInterrupt(irq, isrRising, RISING);

    unsigned long start = millis();
    while (millis() - start < 1000) {
      if (Serial.available()) {
        Serial.read();
        stopped = true;
        break;
      }
      delay(10);
    }

    detachInterrupt(irq);
    if (stopped) break;

    noInterrupts();
    uint32_t count = edgeCount;
    interrupts();

    Serial.print(count);
    Serial.println(F(" Hz"));
  }
}

static void cmdPullup() {
  Serial.print(F("Pin: "));
  int pin = readPin(true);
  if (pin == -1) return;

  pinMode(pin, INPUT_PULLUP);
  Serial.print(PlatformHal::pinName(pin));
  Serial.println(F(" pull-up enabled."));
}

static void cmdPulldown() {
  Serial.print(F("Pin: "));
  int pin = readPin(true);
  if (pin == -1) return;

  pinMode(pin, INPUT_PULLDOWN);
  Serial.print(PlatformHal::pinName(pin));
  Serial.println(F(" pull-down enabled."));
}

static void cmdReset() {
  Serial.print(F("Pin: "));
  int pin = readPin();
  if (pin == -1) return;

  PlatformHal::pwmStop(pin);
  if (lastPwmPin == pin) lastPwmPin = -1;
  pinMode(pin, INPUT);
  Serial.print(PlatformHal::pinName(pin));
  Serial.println(F(" reset to INPUT."));
}

void DioMode::hizAll() {
  UartMode::releasePins();
  I2cMode::releasePins();
  SpiMode::releasePins();
  if (lastPwmPin != -1) {
    PlatformHal::pwmStop(lastPwmPin);
    pinMode(lastPwmPin, INPUT);
    lastPwmPin = -1;
  }
  Serial.println(F("All active bus pins set to Hi-Z (INPUT). Reconfigure or run 'sys reset' to restore buses."));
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
  } else if (command == "hiz") {
    DioMode::hizAll();
  } else if (command == "pins") {
    PlatformHal::printPinsTable();
  } else {
    String upper = command;
    upper.toUpperCase();
    Serial.print(F("[DIO] "));
    Serial.print(upper);
    Serial.println(F(" — not implemented yet."));
  }
}
