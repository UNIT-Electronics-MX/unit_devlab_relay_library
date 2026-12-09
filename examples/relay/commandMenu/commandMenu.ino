/**
 * @file    commandMenu.ino
 * @brief   Menu with the I2C commands of the UE0161 relay module. Each option
 *          shows the byte sent and the raw answer.
 *
 *          Serial Monitor at 115200 baud. Type the option and press Enter.
 *          Options that need a value take it in hexadecimal: "7 30". The
 *          thresholds (16 and 17) are a decimal percentage: "16 70".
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
#elif defined(ARDUINO_ARCH_ESP32)
  constexpr uint8_t I2C_SDA = 6U, I2C_SCL = 7U;
#else
  constexpr uint8_t I2C_SDA = SDA, I2C_SCL = SCL;
#endif

// Automatic mode of the UE0161, firmware 1.3.
constexpr uint8_t CMD_SET_AUTO_MODE = 0x80, CMD_GET_AUTO_MODE = 0x81;
constexpr uint8_t CMD_SET_ON_THRESHOLD = 0x82, CMD_GET_ON_THRESHOLD = 0x83;
constexpr uint8_t CMD_SET_OFF_THRESHOLD = 0x84, CMD_GET_OFF_THRESHOLD = 0x85;
constexpr uint8_t CMD_GET_ANALOG_PERCENT = 0x86;

DevLab_Relay relay;  // finds the module by itself

void printMenu() {
  Serial.println(F("\n=== I2C commands ==="));
  Serial.println(F("Relay"));
  Serial.println(F("  1      on                      0xA1"));
  Serial.println(F("  2      off                     0xA0"));
  Serial.println(F("  3      toggle                  0xA2"));
  Serial.println(F("  4      read state              0x40"));
  Serial.println(F("I2C address"));
  Serial.println(F("  5      read address            0x20"));
  Serial.println(F("  6      stored or factory       0x24"));
  Serial.println(F("  7 hex  change address          0x21 + value (08 to 77)"));
  Serial.println(F("  8      factory reset           0x23, then 0xF0"));
  Serial.println(F("  9      save config             0x22"));
  Serial.println(F("Pads (firmware 1.2)"));
  Serial.println(F("  13     read AN_SIG (analog)    0x60"));
  Serial.println(F("  14     read RX (digital)       0x41"));
  Serial.println(F("Automatic mode from AN_SIG (firmware 1.3)"));
  Serial.println(F("  15 0|1 manual or automatic     0x80 + value"));
  Serial.println(F("  16 pct ON threshold  (0..100)  0x82 + value"));
  Serial.println(F("  17 pct OFF threshold (0..100)  0x84 + value"));
  Serial.println(F("  18     read settings and level 0x81 0x83 0x85 0x86"));
  Serial.println(F("User data (one byte kept in flash)"));
  Serial.println(F("  10 hex save byte               0x3A + value"));
  Serial.println(F("  11     read byte               0x3B"));
  Serial.println(F("Module"));
  Serial.println(F("  12     restart                 0xF0"));
  Serial.println(F("  i      identification          0x00 to 0x04"));
  Serial.println(F("  x hex  send any command byte"));
  Serial.println(F("  m      show this menu"));
}

void printHex(uint8_t value) {
  Serial.print(F("0x"));
  if (value < 0x10U) Serial.print('0');
  Serial.print(value, HEX);
}

// Sends one byte, reads the answer and prints both.
bool transfer(uint8_t command, uint8_t *data, uint8_t length = 1) {
  Serial.print(F("  TX "));
  printHex(command);
  if (!relay.protocol().readCommand(relay.address(), command, data, length, 20)) {
    Serial.println(F("  -> no response"));
    return false;
  }
  Serial.print(F("  RX"));
  for (uint8_t i = 0; i < length; ++i) {
    Serial.print(' ');
    printHex(data[i]);
  }
  Serial.println();
  return true;
}

// Two-byte setting: the command and then the value.
void setSetting(uint8_t command, uint8_t value) {
  uint8_t answer;
  if (!transfer(command, &answer) || !transfer(value, &answer)) return;
  Serial.println((answer & 0x0FU) == DDP_STATUS_OK ? F("  accepted") : F("  rejected"));
}

void readAutoSettings() {
  uint8_t mode, on, off, level;
  if (!transfer(CMD_GET_AUTO_MODE, &mode) || !transfer(CMD_GET_ON_THRESHOLD, &on) ||
      !transfer(CMD_GET_OFF_THRESHOLD, &off) || !transfer(CMD_GET_ANALOG_PERCENT, &level)) return;
  Serial.print(mode ? F("  automatic") : F("  manual"));
  Serial.print(F(", ON "));
  Serial.print(on);
  Serial.print(F("%, OFF "));
  Serial.print(off);
  Serial.print(F("%, AN_SIG "));
  Serial.print(level);
  Serial.println('%');
}

// The module reboots after these: wait, then talk to it at the right address.
void reconnect(uint8_t address) {
  delay(300);
  if (relay.connect(address)) {
    Serial.print(F("  module ready at "));
    printHex(address);
    Serial.println();
  } else {
    Serial.println(F("  module not found after restart"));
  }
}

void restartModule(uint8_t addressAfter) {
  Serial.println(F("  TX 0xF0"));
  relay.protocol().writeByte(relay.address(), CMD_RESET);
  reconnect(addressAfter);
}

void relayCommand(uint8_t command) {
  uint8_t answer;
  if (!transfer(command, &answer)) return;
  Serial.println((answer & 0x10U) ? F("  relay ON") : F("  relay OFF"));
}

void identification() {
  uint8_t d[4];
  if (transfer(CMD_GET_DEVICE_ID, d, 2)) {
    Serial.print(F("  device ID 0x"));
    Serial.println(d[0] | (d[1] << 8), HEX);
  }
  const struct { uint8_t command; const char *name; } versions[] = {
      {CMD_GET_FIRMWARE_VERSION, "firmware"},
      {CMD_GET_HARDWARE_VERSION, "hardware"},
      {CMD_GET_PROTOCOL, "protocol"}};
  for (const auto &v : versions) {
    if (!transfer(v.command, d, 2)) continue;
    Serial.print(F("  "));
    Serial.print(v.name);
    Serial.print(' ');
    Serial.print(d[0]);
    Serial.print('.');
    Serial.println(d[1]);
  }
  transfer(CMD_GET_CAPABILITIES, d, 4);
}

void run(const String &option, long value) {
  uint8_t answer;

  if (option == "1") relayCommand(CMD_RELAY_ON);
  else if (option == "2") relayCommand(CMD_RELAY_OFF);
  else if (option == "3") relayCommand(CMD_RELAY_TOGGLE);
  else if (option == "4") {
    if (transfer(CMD_READ_GPIO0, &answer)) Serial.println(answer ? F("  relay ON") : F("  relay OFF"));
  } else if (option == "5") {
    transfer(CMD_GET_I2C_ADDR, &answer);
  } else if (option == "6") {
    if (transfer(CMD_GET_I2C_STATUS, &answer)) Serial.println(answer ? F("  stored in flash") : F("  factory"));
  } else if (option == "7") {
    if (value < 0x08 || value > 0x77) {
      Serial.println(F("  use: 7 30   (08 to 77)"));
    } else if (relay.protocol().ping((uint8_t)value) && value != relay.address()) {
      Serial.println(F("  that address is already in use"));
    } else if (transfer(CMD_SET_I2C_ADDR, &answer) && transfer((uint8_t)value, &answer)) {
      reconnect((uint8_t)value);  // the module restarts by itself
    }
  } else if (option == "8") {
    if (transfer(CMD_RESET_FACTORY, &answer)) restartModule(relay.factoryAddress());
  } else if (option == "9") {
    transfer(CMD_SAVE_CONFIG, &answer);
  } else if (option == "10") {
    if (value < 0 || value > 0xFF) {
      Serial.println(F("  use: 10 5A   (00 to FF)"));
    } else if (transfer(CMD_LEGACY_SAVE_DATA, &answer)) {
      transfer((uint8_t)value, &answer);
    }
  } else if (option == "11") {
    transfer(CMD_LEGACY_READ_DATA, &answer);
  } else if (option == "12") {
    restartModule(relay.address());
  } else if (option == "13") {
    uint8_t d[2];
    if (transfer(CMD_READ_ADC0, d, 2)) {
      Serial.print(F("  AN_SIG "));
      Serial.print(d[0] | (d[1] << 8));
      Serial.println(F(" of 4095"));
    }
  } else if (option == "14") {
    if (transfer(CMD_READ_GPIO1, &answer)) Serial.println(answer ? F("  RX high") : F("  RX low"));
  } else if (option == "15") {
    if (value != 0 && value != 1) Serial.println(F("  use: 15 1   or   15 0"));
    else setSetting(CMD_SET_AUTO_MODE, (uint8_t)value);
  } else if (option == "16" || option == "17") {
    if (value < 0 || value > 100) Serial.println(F("  use: 16 70   (0 to 100)"));
    else setSetting(option == "16" ? CMD_SET_ON_THRESHOLD : CMD_SET_OFF_THRESHOLD, (uint8_t)value);
  } else if (option == "18") {
    readAutoSettings();
  } else if (option == "i") {
    identification();
  } else if (option == "x") {
    if (value < 0 || value > 0xFF) Serial.println(F("  use: x 40"));
    else transfer((uint8_t)value, &answer);
  } else if (option == "m") {
    printMenu();
  } else {
    Serial.println(F("  unknown option, type m for the menu"));
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);

  relay.setClock(100000);
  if (!relay.beginRecovered(I2C_SDA, I2C_SCL, 20000, false)) {
    Serial.println(F("Relay module not found; check wiring, power and address"));
    return;
  }
  relay.printInfo(Serial);
  printMenu();
}

void loop() {
  if (!relay.isConnected() || !Serial.available()) return;

  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.length() == 0U) return;

  const int space = line.indexOf(' ');
  const String option = space < 0 ? line : line.substring(0, space);
  long value = -1;
  if (space > 0) {
    const String text = line.substring(space + 1);
    char *end = nullptr;
    const int base = (option == "16" || option == "17") ? 10 : 16;
    const long parsed = strtol(text.c_str(), &end, base);
    if (end != text.c_str() && *end == '\0') value = parsed;
  }
  Serial.print(F("\n> "));
  Serial.println(line);
  run(option, value);
}
