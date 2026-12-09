/**
 * @file    autoMode.ino
 * @brief   UE0161 (firmware 1.3 or later): the module switches the relay from
 *          the AN_SIG level by itself. This sketch sets the limits, enables the
 *          mode and shows what happens.
 *
 *          Serial Monitor at 115200 baud: a = automatic, m = manual (relay off).
 *
 * AN_SIG must stay between GND and VSYS (about 3 V). A potentiometer works:
 * ends to VSYS and GND, wiper to AN_SIG.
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

// ON above OFF: energizes as the signal rises. Swap them for the opposite.
constexpr uint8_t ON_PERCENT = 70;
constexpr uint8_t OFF_PERCENT = 30;

DevLab_Relay relay;  // finds the module by itself
uint32_t lastReport = 0;

void setup() {
  Serial.begin(115200);
  delay(500);

  relay.setClock(100000);
  if (!relay.beginRecovered(I2C_SDA, I2C_SCL, 20000, false)) {
    Serial.println("Relay module not found; check wiring, power and address");
    return;
  }
  if (!relay.supportsAutoMode()) {
    Serial.println("This module or firmware has no automatic mode");
    return;
  }
  if (!relay.setThresholds(ON_PERCENT, OFF_PERCENT) || !relay.setAutoMode(true)) {
    Serial.println("ERROR configuring automatic mode");
    return;
  }
  Serial.println("Automatic mode on. a = automatic, m = manual");
}

void loop() {
  if (!relay.supportsAutoMode()) return;

  if (Serial.available()) {
    const char key = Serial.read();
    if (key == 'a') relay.setAutoMode(true);
    if (key == 'm') relay.off();  // any relay command returns to manual
  }

  if (millis() - lastReport < 500) return;
  lastReport = millis();

  uint8_t level = 0;
  bool energized = false, automatic = false;
  if (!relay.readAnalogPercent(level) || !relay.readState(energized) ||
      !relay.readAutoMode(automatic)) {
    Serial.println("ERROR reading the module");
    return;
  }
  Serial.print("AN_SIG ");
  Serial.print(level);
  Serial.print("%  relay ");
  Serial.print(energized ? "ON " : "OFF");
  Serial.println(automatic ? "  (automatic)" : "  (manual)");
}
