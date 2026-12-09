/**
 * @file    testAux.ino
 * @brief   Tests the AN_SIG and RX pads of the UE0161 (firmware 1.2 or later).
 *          The master drives each pad low and high and reads it back over I2C.
 *
 *          Serial Monitor at 115200 baud. Send any character to run it again.
 *
 * Wiring: SDA, SCL, VIN (5 V) and GND as usual, plus, each through 1 kOhm:
 *         AN_PIN -> AN_SIG (J3 pin 5)
 *         RX_PIN -> RX     (J3 pin 4)
 */

#include <Arduino.h>
#include <Wire.h>
#include <DevLab_Relay.h>

#if defined(ARDUINO_ARCH_RP2040)  // Pulsar RP2350A
constexpr int I2C_SDA = 24, I2C_SCL = 25;
constexpr int AN_PIN = 23;
constexpr int RX_PIN = 26;
#else  // ESP32
constexpr int I2C_SDA = 6, I2C_SCL = 7;
constexpr int AN_PIN = 10;
constexpr int RX_PIN = 11;
#endif

constexpr uint16_t LOW_LIMIT = 200;    // out of 4095
constexpr uint16_t HIGH_LIMIT = 3900;  // 3.3 V is above VSYS, so it saturates

DevLab_Relay relay;
int failures = 0;

bool readAnalog(uint16_t &value) {
  uint8_t d[2];
  if (!relay.protocol().readCommand(relay.address(), CMD_READ_ADC0, d, 2)) return false;
  value = d[0] | (d[1] << 8);
  return true;
}

bool readRx(uint8_t &level) {
  return relay.protocol().readCommand(relay.address(), CMD_READ_GPIO1, &level, 1);
}

// Drives both pads and checks both readings, which also catches a short between
// the two neighbouring pads.
void check(bool analogHigh, bool rxHigh) {
  digitalWrite(AN_PIN, analogHigh);
  digitalWrite(RX_PIN, rxHigh);
  delay(60);  // the module samples every 20 ms

  uint16_t analog = 0;
  uint8_t level = 0xFF;
  const bool read = readAnalog(analog) && readRx(level);
  const bool analogOk = read && (analogHigh ? analog >= HIGH_LIMIT : analog <= LOW_LIMIT);
  const bool rxOk = read && level == (rxHigh ? 1 : 0);

  Serial.printf("  %s  AN_SIG %s -> %4u    %s  RX %s -> %u\n",
                analogOk ? "OK  " : "FAIL", analogHigh ? "high" : "low ", analog,
                rxOk ? "OK  " : "FAIL", rxHigh ? "high" : "low ", level);
  if (!analogOk) ++failures;
  if (!rxOk) ++failures;
}

void runTest() {
  failures = 0;
  Serial.println("\n=== AN_SIG and RX test ===");
  if (!relay.begin()) {
    Serial.println("  FAIL  relay module not found");
    return;
  }
  const DevLabDDP::DeviceInfo &info = relay.deviceInfo();
  if (!(info.capabilities & DDP_CAP_ANALOG_INPUT)) {
    Serial.println("  FAIL  this firmware cannot read the pads; load 1.2 or later");
    return;
  }
  pinMode(AN_PIN, OUTPUT);
  pinMode(RX_PIN, OUTPUT);
  check(false, true);
  check(true, false);
  check(false, false);
  check(true, true);
  pinMode(AN_PIN, INPUT);
  pinMode(RX_PIN, INPUT);

  if (failures == 0) Serial.println("RESULT: both pads OK");
  else Serial.printf("RESULT: %d check(s) failed\n", failures);
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 5000) delay(10);
  delay(100);
  relay.setClock(100000);
  relay.beginRecovered(I2C_SDA, I2C_SCL);
  runTest();
}

void loop() {
  if (!Serial.available()) return;
  delay(20);
  while (Serial.available()) Serial.read();
  runTest();
}
