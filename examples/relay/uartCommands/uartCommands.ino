/**
 * @file    uartCommands.ino
 * @brief   UE0161 (firmware 1.4 or later) controlled over UART only, with a
 *          simple menu.
 *
 *          Serial Monitor at 115200 baud, with "New Line" as line ending.
 *          Type an option number and press Enter. The text commands of the
 *          module (on, off, th 70 30...) also work.
 *
 *          The module sends its status once a second; this sketch only shows it
 *          when it changes, or after "status".
 *
 * Wiring: VIN (5 V), GND, and
 *         UART_TX_PIN -> module RX (J3 pin 4), through 1 kOhm
 *         UART_RX_PIN <- module TX (J3 pin 3)
 *
 *   STM32: PA9 TX, PA10 RX (USART1)
 *   AVR:   Serial1 on boards that have it (Mega 18/19, Leonardo 1/0). Uno/Nano:
 *          D11 TX, D10 RX with SoftwareSerial, which can lose characters at
 *          115200 baud. On a 5 V board lower TX to 3.3 V (add 2 kOhm from the
 *          module RX pad to GND, after the 1 kOhm).
 */

#include <Arduino.h>

#if defined(ARDUINO_ARCH_RP2040)  // Pulsar RP2350A: GPIO26 TX, GPIO27 RX
  #define MODULE_UART Serial2
#elif defined(ARDUINO_ARCH_ESP32)
  #define MODULE_UART Serial1
  constexpr int UART_RX_PIN = 4, UART_TX_PIN = 5;
#elif defined(ARDUINO_ARCH_STM32)
  #if STM32_CORE_VERSION_MAJOR >= 3
    Uart moduleSerial(PA10, PA9);  // RX, TX
  #else
    HardwareSerial moduleSerial(PA10, PA9);  // RX, TX
  #endif
  #define MODULE_UART moduleSerial
#elif defined(ARDUINO_ARCH_AVR)
  #if defined(HAVE_HWSERIAL1)
    #define MODULE_UART Serial1
  #else
    #include <SoftwareSerial.h>
    SoftwareSerial moduleSerial(10, 11);  // RX, TX
    #define MODULE_UART moduleSerial
  #endif
#else
  #error "Use an ESP32, RP2040, RP2350, STM32, or AVR master"
#endif

String moduleLine;
String typedLine;
String lastStatus;
bool showNextStatus = true;
uint32_t waitingSince = 0;  // time of the command still unanswered, or 0

void printMenu() {
  Serial.println();
  Serial.println("===== UE0161 over UART =====");
  Serial.println("  1        relay on");
  Serial.println("  2        relay off");
  Serial.println("  3        toggle");
  Serial.println("  4        status");
  Serial.println("  5        automatic mode");
  Serial.println("  6        manual mode");
  Serial.println("  7 70 30  thresholds: ON at 70 %, OFF at 30 %");
  Serial.println("  m        show this menu");
}

// Turns a menu option into the command of the module. Anything else is sent as is.
String toCommand(const String &typed) {
  if (typed == "1") return "on";
  if (typed == "2") return "off";
  if (typed == "3") return "toggle";
  if (typed == "4") return "status";
  if (typed == "5") return "auto";
  if (typed == "6") return "manual";
  if (typed.startsWith("7 ")) return "th " + typed.substring(2);
  return typed;
}

void sendToModule(const String &typed) {
  if (typed == "m") {
    printMenu();
    return;
  }
  if (typed == "7") {
    Serial.println("Add both limits, for example: 7 70 30");
    return;
  }
  const String command = toCommand(typed);
  Serial.print("-> ");
  Serial.println(command);
  if (command == "status") showNextStatus = true;
  MODULE_UART.print(command);
  MODULE_UART.print('\n');
  waitingSince = millis();
}

void handleModuleLine(const String &line) {
  if (line == "ok" || line == "error") waitingSince = 0;
  if (line.startsWith("UE0161")) {
    // The analog reading jitters, so compare everything except "an=".
    const int an = line.indexOf(" an=");
    const String status = an < 0 ? line : line.substring(0, an) + line.substring(an + 7);
    if (status == lastStatus && !showNextStatus) return;
    lastStatus = status;
    showNextStatus = false;
  }
  Serial.print("<- ");
  Serial.println(line);
}

void setup() {
  Serial.begin(115200);
  delay(500);
#if defined(ARDUINO_ARCH_RP2040)
  MODULE_UART.setFIFOSize(256);
  MODULE_UART.begin(115200);
#elif defined(ARDUINO_ARCH_ESP32)
  MODULE_UART.begin(115200, SERIAL_8N1, UART_RX_PIN, UART_TX_PIN);
#else
  MODULE_UART.begin(115200);
#endif
  printMenu();
}

void loop() {
  while (MODULE_UART.available()) {
    const char c = (char)MODULE_UART.read();
    if (c == '\n') {
      moduleLine.trim();
      if (moduleLine.length() > 0) handleModuleLine(moduleLine);
      moduleLine = "";
    } else if (moduleLine.length() < 80) {
      moduleLine += c;
    }
  }

  while (Serial.available()) {
    const char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      typedLine.trim();
      if (typedLine.length() > 0) sendToModule(typedLine);
      typedLine = "";
    } else if (typedLine.length() < 40) {
      typedLine += c;
    }
  }

  if (waitingSince != 0 && millis() - waitingSince > 1000) {
    Serial.println("No answer: check TX -> RX, RX <- TX, GND and firmware 1.4");
    waitingSince = 0;
  }
}
