/**
 * @file multiRelay.ino
 * @brief Uses several relay modules at different I2C addresses at once.
 *
 * It finds every module on the bus, whatever its address, and handles each one
 * separately. It also works with a single module.
 *
 * Addresses are assigned automatically. Every new module comes at the factory
 * address, so the sketch moves it to the next free address (0x40, 0x41, ...) and
 * leaves the factory address free for the following one. Connect new modules ONE
 * AT A TIME and wait for the "New module" message: two modules at the factory
 * address cannot be told apart.
 *
 * The address is stored in the module and kept after power loss.
 *
 * Serial commands (115200 baud):
 *   scan           search the bus again
 *   change 40 45   move the module at 0x40 to 0x45
 *   auto off       stop assigning addresses ("auto on" resumes)
 *
 * To put a module back at the factory address: "auto off", then "change 40 <factory>"
 * (or use the changeAddress example and its "reset" command).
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

constexpr uint8_t MAX_MODULES = 4U;
constexpr uint8_t FIRST_ASSIGNED_ADDRESS = 0x40U;
constexpr uint32_t NEW_MODULE_CHECK_MS = 1000U;
constexpr uint32_t TICK_MS = 1000U;

// One object per module, all on the same bus.
DevLab_Relay modules[MAX_MODULES];
DevLab_Relay candidate;  // Looks for a new module at the factory address.
uint8_t moduleCount = 0U;
bool autoAssign = true;
uint32_t lastCheckMs = 0U;
uint32_t lastTickMs = 0U;
uint32_t step = 0U;
String inputLine;

void printAddress(uint8_t address) {
  Serial.print("0x");
  if (address < 0x10U) Serial.print('0');
  Serial.print(address, HEX);
}

// Finds the modules and gives each object one of the addresses.
void scanModules() {
  uint8_t list[MAX_MODULES];
  const uint8_t found = modules[0].findDevices(list, MAX_MODULES);

  moduleCount = 0U;
  for (uint8_t i = 0U; i < found; ++i) {
    if (!modules[moduleCount].connect(list[i])) continue;
    ++moduleCount;
  }

  Serial.print("Modules: ");
  Serial.print(moduleCount);
  for (uint8_t i = 0U; i < moduleCount; ++i) {
    Serial.print("  ");
    printAddress(modules[i].address());
  }
  Serial.println();
}

// First address, from FIRST_ASSIGNED_ADDRESS up, where no device answers.
// Returns 0 if none.
uint8_t nextFreeAddress() {
  for (uint8_t address = FIRST_ASSIGNED_ADDRESS; address <= 0x77U; ++address) {
    if (!modules[0].bus().ping(address)) return address;
  }
  return 0U;
}

// If there is a module at the factory address, moves it to the next free one.
// Returns true when it did.
bool assignNewModule() {
  if (!candidate.connect(DevLab_Relay::DEFAULT_ADDRESS)) return false;

  const uint8_t address = nextFreeAddress();
  // changeAddress() refuses an address that is already in use.
  if (address == 0U || !candidate.changeAddress(address)) {
    Serial.println("ERROR: could not assign an address to the new module");
    return false;
  }
  Serial.print("New module: factory address -> ");
  printAddress(address);
  Serial.println();
  return true;
}

void changeAddress(uint8_t from, uint8_t to) {
  for (uint8_t i = 0U; i < moduleCount; ++i) {
    if (modules[i].address() != from) continue;
    Serial.println(modules[i].changeAddress(to) ? "OK: address changed"
                                                : "ERROR: address not changed");
    scanModules();
    return;
  }
  Serial.println("ERROR: no module at that address");
}

void printHelp() {
  Serial.println("Commands: scan | change <old_hex> <new_hex> | auto on | auto off");
}

void processCommand(String line) {
  line.trim();
  line.toLowerCase();

  if (line == "scan") {
    scanModules();
    return;
  }
  if (line == "auto on" || line == "auto off") {
    autoAssign = line == "auto on";
    Serial.println(autoAssign ? "Automatic addresses: on" : "Automatic addresses: off");
    return;
  }
  if (line.startsWith("change ")) {
    char *end = nullptr;
    const long from = strtol(line.c_str() + 7, &end, 16);
    const long to = strtol(end, nullptr, 16);
    if (from >= 0x08L && from <= 0x77L && to >= 0x08L && to <= 0x77L) {
      changeAddress((uint8_t)from, (uint8_t)to);
      return;
    }
  }
  printHelp();
}

void readCommands() {
  while (Serial.available() > 0) {
    const char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      if (inputLine.length() > 0U) processCommand(inputLine);
      inputLine = "";
    } else if (inputLine.length() < 32U) {
      inputLine += c;
    }
  }
}

// What this example does with each module. Returns false if it stopped answering.
bool handleModule(DevLab_Relay &d, uint8_t index) {
  // Only the module whose turn it is stays on; the others are switched off.
  const bool on = (step % moduleCount) == index;
  bool state = false;
  if (!d.set(on, &state)) return false;
  if (on) {
    printAddress(d.address());
    Serial.println("  ON");
  }
  return true;
}

void setup() {
  // RST wire to the module (optional). Release it: an unconfigured pin can hold the module in reset.
  pinMode(RST_PIN, INPUT);
  Serial.begin(115200);
  // Wait 3 s so the Serial monitor can attach.
  delay(3000U);

  for (uint8_t i = 0U; i < MAX_MODULES; ++i) {
    modules[i].begin(SDA_PIN, SCL_PIN, I2C_FREQ);
  }
  candidate.begin(SDA_PIN, SCL_PIN, I2C_FREQ);
  assignNewModule();
  scanModules();
  printHelp();
}

void loop() {
  readCommands();

  // Look for a newly connected module once per second.
  if (autoAssign && moduleCount < MAX_MODULES && millis() - lastCheckMs >= NEW_MODULE_CHECK_MS) {
    lastCheckMs = millis();
    if (assignNewModule()) scanModules();
  }

  if (moduleCount == 0U) {
    delay(1000U);
    scanModules();
    return;
  }

  if (millis() - lastTickMs < TICK_MS) return;
  lastTickMs = millis();
  ++step;

  for (uint8_t i = 0U; i < moduleCount; ++i) {
    if (!handleModule(modules[i], i)) {
      Serial.print("Lost the module at ");
      printAddress(modules[i].address());
      Serial.println();
      scanModules();
      return;
    }
  }
}
