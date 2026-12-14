/**
 * @file    relayConsole.ino
 * @brief   Control of a DevLab I2C relay module from the Serial Monitor
 *          (115200 baud).
 *            1 = on, 0 = off, t = toggle, r = read state, i = address info,
 *            a<hex> = change address (for example a30), f = factory reset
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

constexpr uint32_t I2C_CLOCK_HZ = 100000U;

// Finds the module by itself. If you changed its address: relay(Wire, 0x30);
DevLab_Relay relay;

void printState() {
  bool state = false;
  if (!relay.readState(state)) {
    Serial.println("ERROR reading relay state");
    return;
  }
  Serial.println(state ? "Relay: ON" : "Relay: OFF");
}

void printAddress() {
  uint8_t address = 0;
  bool stored = false;
  if (!relay.readAddress(address) || !relay.usingStoredAddress(stored)) {
    Serial.println("ERROR reading the address");
    return;
  }
  Serial.print("Address 0x");
  Serial.print(address, HEX);
  Serial.println(stored ? " (stored)" : " (factory)");
}

void setup() {
  Serial.begin(115200);
  delay(500);

  relay.setClock(I2C_CLOCK_HZ);
  if (!relay.beginRecovered(I2C_SDA, I2C_SCL, 20000, false)) {
    Serial.println("Relay module not found; check wiring, power and address");
    return;
  }
  relay.printInfo(Serial);
  Serial.println("1 = on, 0 = off, t = toggle, r = read, i = address,");
  Serial.println("a<hex> = change address, f = factory reset");
}

void loop() {
  if (!relay.isConnected() || !Serial.available()) return;

  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.length() == 0U) return;

  switch (line[0]) {
    case '1': relay.on(); printState(); break;
    case '0': relay.off(); printState(); break;
    case 't': relay.toggle(); printState(); break;
    case 'r': printState(); break;
    case 'i': printAddress(); break;
    case 'a': {
      const long value = strtol(line.c_str() + 1, nullptr, 16);
      if (value < 0x08L || value > 0x77L || !relay.changeAddress((uint8_t)value)) {
        Serial.println("ERROR address not changed (use 08 to 77, and a free one)");
        break;
      }
      printAddress();
      break;
    }
    case 'f':
      if (!relay.resetFactoryAddress()) {
        Serial.println("ERROR factory reset failed");
        break;
      }
      printAddress();
      break;
    default: Serial.println("Unknown command");
  }
}
