/**
 * @file    relayUart.ino
 * @brief   Control the relay over I2C and check each change against the status
 *          the module reports over UART. UE0161 with firmware 1.1 or later.
 *
 *          Serial Monitor at 115200 baud: 1 = on, 0 = off, t = toggle.
 *
 * Wiring: SDA, SCL, VIN (5 V) and GND as usual, plus
 *         module TX (J3 pin 3) -> UART_RX_PIN. The module only transmits.
 *
 *   STM32: PA10 (USART1 RX)
 *   AVR:   RX1 on boards with Serial1 (Mega 19, Leonardo 0). Uno/Nano: D10
 *          with SoftwareSerial, which can lose characters at 115200 baud.
 *
 * The module sends one line like this on every change and once a second:
 *         UE0161 fw=1.1 addr=0x3B relay=0
 */

#include <Arduino.h>
#include <Wire.h>
#include <DevLab_Relay.h>

#if defined(ARDUINO_ARCH_RP2040)
  #if defined(PIN_WIRE1_SDA) && defined(PIN_WIRE1_SCL) && \
      PIN_WIRE1_SDA == 24U && PIN_WIRE1_SCL == 25U
    constexpr uint8_t I2C_SDA = 24U, I2C_SCL = 25U;  // Pulsar connector pins
  #else
    constexpr uint8_t I2C_SDA = 12U, I2C_SCL = 13U;
  #endif
  #define MODULE_UART Serial2
  constexpr uint8_t UART_RX_PIN = PIN_SERIAL2_RX;  // GPIO27 on the Pulsar RP2350A
#elif defined(ARDUINO_ARCH_ESP32)
  constexpr uint8_t I2C_SDA = 6U, I2C_SCL = 7U;
  #define MODULE_UART Serial1
  constexpr uint8_t UART_RX_PIN = 4U;
#elif defined(ARDUINO_ARCH_STM32)
  constexpr uint8_t I2C_SDA = SDA, I2C_SCL = SCL;
  #if STM32_CORE_VERSION_MAJOR >= 3
    Uart moduleSerial(PA10, PA9);  // RX, TX
  #else
    HardwareSerial moduleSerial(PA10, PA9);  // RX, TX
  #endif
  #define MODULE_UART moduleSerial
  constexpr uint32_t UART_RX_PIN = PA10;
#elif defined(ARDUINO_ARCH_AVR)
  constexpr uint8_t I2C_SDA = SDA, I2C_SCL = SCL;
  #if defined(HAVE_HWSERIAL1)
    #define MODULE_UART Serial1
    constexpr uint8_t UART_RX_PIN = 0U;  // the RX1 pin of the board
  #else
    #include <SoftwareSerial.h>
    SoftwareSerial moduleSerial(10, 11);  // RX, TX
    #define MODULE_UART moduleSerial
    constexpr uint8_t UART_RX_PIN = 10U;
  #endif
#else
  #error "Use an ESP32, RP2040, RP2350, STM32, or AVR master"
#endif

constexpr uint32_t UART_TIMEOUT_MS = 2000U;  // the module reports at least once a second

DevLab_Relay relay;  // finds the module by itself

String uartLine;
int expectedState = -1;  // state waiting to be confirmed, or -1
uint32_t commandTime = 0;
uint32_t lastLineTime = 0;
bool uartLost = false;

void handleLine(const String &line) {
  const int mark = line.indexOf("relay=");
  if (!line.startsWith("UE0161") || mark < 0) return;  // incomplete line

  lastLineTime = millis();
  uartLost = false;
  const int state = line[mark + 6] == '1' ? 1 : 0;

  Serial.print("UART <- ");
  Serial.println(line);

  if (expectedState == state) {
    Serial.println("        confirmed");
    expectedState = -1;
  }
}

void readUart() {
  while (MODULE_UART.available()) {
    const char c = (char)MODULE_UART.read();
    if (c == '\n') {
      uartLine.trim();
      handleLine(uartLine);
      uartLine = "";
    } else if (uartLine.length() < 64U) {
      uartLine += c;
    } else {
      uartLine = "";
    }
  }
}

void handleKey(char key) {
  bool state = false;
  bool sent;
  if (key == '1') sent = relay.on(&state);
  else if (key == '0') sent = relay.off(&state);
  else if (key == 't') sent = relay.toggle(&state);
  else return;

  if (!sent) {
    Serial.println("I2C -> ERROR sending the command");
    return;
  }
  Serial.println(state ? "I2C -> relay ON" : "I2C -> relay OFF");
  expectedState = state ? 1 : 0;
  commandTime = millis();
}

void setup() {
  Serial.begin(115200);
  delay(500);

#if defined(ARDUINO_ARCH_RP2040)
  MODULE_UART.setFIFOSize(256);
  MODULE_UART.begin(115200);
#elif defined(ARDUINO_ARCH_ESP32)
  MODULE_UART.begin(115200, SERIAL_8N1, UART_RX_PIN, -1);
#else
  MODULE_UART.begin(115200);
#endif

  relay.setClock(100000);
  if (!relay.beginRecovered(I2C_SDA, I2C_SCL, 20000, false)) {
    Serial.println("Relay module not found over I2C; showing UART only");
  } else {
    relay.printInfo(Serial);
    relay.off();
  }
  Serial.print("Listening for UART on pin ");
  Serial.println(UART_RX_PIN);
  Serial.println("1 = on, 0 = off, t = toggle");
  lastLineTime = millis();
}

void loop() {
  readUart();
  if (Serial.available()) handleKey((char)Serial.read());

  if (expectedState >= 0 && millis() - commandTime > UART_TIMEOUT_MS) {
    Serial.println("        NOT confirmed over UART");
    expectedState = -1;
  }
  if (!uartLost && millis() - lastLineTime > UART_TIMEOUT_MS) {
    Serial.println("No UART data: check TX -> RX, GND and firmware 1.1");
    uartLost = true;
  }
}
