/**
 * @file changeAddress.ino
 * @brief Changes the I2C address of the relay module and finds it again at any
 *        address, using DevLab_Relay.
 *
 * The module keeps its own address, so the master does not store anything: at
 * start the sketch looks for it with locate().
 *
 * Open the Serial monitor at 115200 baud:
 *   scan           list the devices on the bus
 *   use <hex>      talk to the module at that address (does not change it)
 *   change <hex>   store a new address in the module (08..77)
 *   change <current> <new> the same for the module at <current>
 *   reset          factory address of the current module
 *   reset <hex>    factory address of the module at that address
 *   read           read the relay state
 *   info           show the current address
 *
 * Compatible with ESP32, RP2040/RP2350, STM32 and AVR.
 *
 * @author Jonathan Mejorado
 * @organization UNIT Electronics MX
 */

#include <Arduino.h>
#include <Wire.h>
#include <DevLab_Relay.h>

#if defined(ARDUINO_ARCH_RP2040) || defined(ARDUINO_ARCH_RP2350)
  #define I2C_BUS Wire
  #if defined(PIN_WIRE1_SDA) && defined(PIN_WIRE1_SCL) && \
      PIN_WIRE1_SDA == 24U && PIN_WIRE1_SCL == 25U
    // Pulsar connector pins.
    constexpr int SDA_PIN = 24;
    constexpr int SCL_PIN = 25;
    constexpr int RST_PIN = 16;  // D3 on the Pulsar
  #else
    // Generic RP2040/RP2350 wiring.
    constexpr int SDA_PIN = 12;
    constexpr int SCL_PIN = 13;
    constexpr int RST_PIN = 16;
  #endif
  constexpr uint32_t I2C_FREQ = 400000UL;
#elif defined(ARDUINO_ARCH_ESP32)
  #define I2C_BUS Wire
  constexpr int SDA_PIN = 6;
  constexpr int SCL_PIN = 7;
  constexpr int RST_PIN = 4;
  constexpr uint32_t I2C_FREQ = 400000UL;
#elif defined(ARDUINO_ARCH_STM32)
  // STM32duino: default I2C pins of the selected board.
  #define I2C_BUS Wire
  constexpr int SDA_PIN = SDA;
  constexpr int SCL_PIN = SCL;
  constexpr int RST_PIN = PB0;
  constexpr uint32_t I2C_FREQ = 400000UL;
#elif defined(ARDUINO_ARCH_AVR)
  // AVR has fixed I2C pins (Uno/Nano: A4/A5, Mega: 20/21, Leonardo: 2/3);
  // SDA/SCL come from the board variant and begin() ignores the pin numbers.
  #define I2C_BUS Wire
  constexpr int SDA_PIN = SDA;
  constexpr int SCL_PIN = SCL;
  constexpr int RST_PIN = 3;
  constexpr uint32_t I2C_FREQ = 100000UL;  // 400 kHz fails through the level shifter on the UNO
#else
#error "Use an ESP32, RP2040, RP2350, STM32, or AVR master"
#endif

constexpr uint8_t FACTORY_ADDRESS = DevLab_Relay::DEFAULT_ADDRESS;
constexpr uint8_t MAX_MODULES = 8U;

DevLab_Relay relay(I2C_BUS, FACTORY_ADDRESS, I2C_FREQ);
String inputLine;

void printAddress(uint8_t address) {
  Serial.print("0x");
  if (address < 0x10U) Serial.print('0');
  Serial.print(address, HEX);
}

void showStatus() {
  Serial.print("Module address: ");
  printAddress(relay.address());
  if (!relay.isConnected()) {
    Serial.println("  (not found)");
    return;
  }
  bool stored = false;
  Serial.print("  (relay module verified");
  if (relay.usingStoredAddress(stored)) {
    Serial.print(stored ? ", address from its flash" : ", factory address");
  }
  Serial.println(")");
}

void printModuleList(const uint8_t *list, uint8_t count) {
  Serial.print("Modules found: ");
  Serial.print(count);
  for (uint8_t i = 0U; i < count; ++i) {
    Serial.print("  ");
    printAddress(list[i]);
  }
  Serial.println();
}

void scanBus() {
  uint8_t list[MAX_MODULES];
  uint8_t count = 0U;
  for (uint8_t address = 0x08U; address <= 0x77U; ++address) {
    if (!relay.bus().ping(address)) continue;
    printAddress(address);
    Serial.print("  ");
    DevLabDDP::DeviceInfo info;
    if (!relay.protocol().identify(address, info)) {
      Serial.println("non-DDP");
      continue;
    }
    Serial.println(DevLabDDP::deviceName(info.deviceId));
    if (DevLab_Relay::isRelay(info.deviceId) && count < MAX_MODULES) {
      list[count++] = address;
    }
  }
  printModuleList(list, count);
}

// locate() tries the factory address and otherwise searches the bus. It adopts
// a module only when exactly one answers.
void locateModule() {
  if (relay.locate()) return;

  uint8_t list[MAX_MODULES];
  const uint8_t count = relay.findDevices(list, MAX_MODULES);
  printModuleList(list, count);
  if (count > 1U) {
    Serial.println("Several modules: choose one with use <hex>");
  }
}

bool parseAddress(const String &text, uint8_t &address) {
  char *end = nullptr;
  const long value = strtol(text.c_str(), &end, 16);
  if (end == text.c_str() || *end != '\0' || value < 0x08L || value > 0x77L) {
    Serial.println("ERROR: address must be hexadecimal, 08..77");
    return false;
  }
  address = (uint8_t)value;
  return true;
}

void useAddress(const String &text) {
  uint8_t address = 0U;
  if (!parseAddress(text, address)) return;

  const uint8_t previous = relay.address();
  if (!relay.connect(address)) {
    Serial.println("ERROR: no relay module at that address");
    relay.connect(previous);
  }
  showStatus();
}

// "<new>" changes the current module; "<current> <new>" the one at <current>.
void changeTo(const String &text) {
  String target = text;
  const int space = text.indexOf(' ');
  uint8_t address = 0U;

  if (space >= 0) {
    target = text.substring(space + 1);
    target.trim();
    uint8_t current = 0U;
    if (!parseAddress(text.substring(0, space), current) || !parseAddress(target, address)) return;

    const uint8_t previous = relay.address();
    if (!relay.connect(current)) {
      Serial.println("ERROR: no relay module at that address");
      relay.connect(previous);
      return;
    }
  }
  if (!parseAddress(target, address)) return;

  // changeAddress() refuses an address that is already in use, stores the new one
  // in the module and updates the object.
  if (relay.changeAddress(address)) {
    Serial.println("OK: address changed");
  } else {
    Serial.println("ERROR: not changed (address in use or module not connected)");
  }
  showStatus();
}

// Restores the factory address. With an address, of the module found there.
void rechangeAddress(const String &text) {
  if (text.length() > 0U) {
    uint8_t address = 0U;
    if (!parseAddress(text, address)) return;

    const uint8_t previous = relay.address();
    if (!relay.connect(address)) {
      Serial.println("ERROR: no relay module at that address");
      relay.connect(previous);
      return;
    }
  }
  if (relay.resetFactoryAddress()) {
    Serial.println("OK: factory address restored");
  } else {
    Serial.println("ERROR: not reset (module not connected or factory address in use)");
  }
  showStatus();
}

// Reads the module once and prints the value.
bool printReading() {
  bool on = false;
  if (!relay.readState(on)) return false;
  Serial.println(on ? "relay: on" : "relay: off");
  return true;
}

void readValue() {
  if (!printReading()) Serial.println("ERROR: read failed");
}

void printHelp() {
  Serial.println("Commands: scan | use <hex> | change [current] <hex> | reset [hex] | read | info");
}

void processCommand(String line) {
  line.trim();
  line.toLowerCase();
  const int space = line.indexOf(' ');
  const String command = space < 0 ? line : line.substring(0, space);
  String value = space < 0 ? String() : line.substring(space + 1);
  value.trim();

  // The commands that talk to the module first look for it: it may have been
  // plugged in after start, or be at another address.
  if (((command == "change" && value.indexOf(' ') < 0) || command == "read" || command == "info" ||
       (command == "reset" && value.length() == 0U)) && !relay.isConnected()) {
    locateModule();
  }

  if (command == "scan") {
    scanBus();
  } else if (command == "use") {
    useAddress(value);
  } else if (command == "change") {
    changeTo(value);
  } else if (command == "reset") {
    rechangeAddress(value);
  } else if (command == "read") {
    readValue();
  } else if (command == "info") {
    showStatus();
  } else {
    printHelp();
  }
}

void setup() {
  // RST wire to the module (optional). Release it: an unconfigured pin can hold the module in reset.
  pinMode(RST_PIN, INPUT);
  Serial.begin(115200);
  // Wait 3 s so the Serial monitor can attach before the module status is printed.
  delay(3000U);

  relay.beginRecovered(SDA_PIN, SCL_PIN);
  if (!relay.busReady()) {
    Serial.println("ERROR: I2C bus is blocked");
  }

  locateModule();
  showStatus();
  printHelp();
}

void loop() {
  while (Serial.available() > 0) {
    const char character = (char)Serial.read();
    if (character == '\r' || character == '\n') {
      if (inputLine.length() > 0U) {
        processCommand(inputLine);
        inputLine = "";
      }
    } else if (inputLine.length() < 32U) {
      inputLine += character;
    }
  }
}
