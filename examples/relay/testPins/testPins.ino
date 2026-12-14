// UE0161 pin test: checks every physical connection of the relay module.
// Serial at 115200 baud. Send any character to run the test again.
//
// Wiring (module -> master). Never connect mains to the contacts for this test.
//   VIN    -> 5V (VIN passes two diodes and a regulator: 3V3 is too low)
//   GND    -> GND
//   SDA    -> SDA_PIN
//   SCL    -> SCL_PIN
//   COM    -> GND
//   NO     -> NO_PIN
//   NC     -> NC_PIN
//   RELAY  -> RELAY_IN_PIN, through a 1 kOhm resistor
//   RST    -> RST_PIN (castellated pad)
// On a 5 V board (AVR) add 2 kOhm from the RELAY pad to GND, after the 1 kOhm.
#include <Arduino.h>
#include <Wire.h>
#include <DevLab_Relay.h>

#if defined(ARDUINO_ARCH_RP2040)  // Pulsar RP2350A and other RP2 boards
constexpr int SDA_PIN = 24;
constexpr int SCL_PIN = 25;
constexpr int NO_PIN = 27;
constexpr int NC_PIN = 29;
constexpr int RELAY_IN_PIN = 23;
constexpr int RST_PIN = 26;
#elif defined(ARDUINO_ARCH_AVR)
constexpr int SDA_PIN = SDA;
constexpr int SCL_PIN = SCL;
constexpr int NO_PIN = 4;
constexpr int NC_PIN = 5;
constexpr int RELAY_IN_PIN = 6;
constexpr int RST_PIN = 3;
#elif defined(ARDUINO_ARCH_STM32)
constexpr int SDA_PIN = SDA;
constexpr int SCL_PIN = SCL;
constexpr int NO_PIN = PB3;
constexpr int NC_PIN = PB4;
constexpr int RELAY_IN_PIN = PB5;
constexpr int RST_PIN = PB10;
#else  // ESP32
constexpr int SDA_PIN = 6;
constexpr int SCL_PIN = 7;
constexpr int NO_PIN = 4;
constexpr int NC_PIN = 5;
constexpr int RELAY_IN_PIN = 10;
constexpr int RST_PIN = 11;
#endif

constexpr uint16_t UE0161_DEVICE_ID = 0x011B;  // this wiring is UE0161 only

constexpr int I2C_READS = 200;
constexpr int RELAY_CYCLES = 5;
constexpr uint32_t SETTLE_MS = 50;  // contact travel and bounce
constexpr uint32_t BUTTON_TIMEOUT_MS = 15000;

DevLab_Relay relay;  // finds the module by itself

// Serial.printf() does not exist on AVR.
void say(const char *format, ...) {
  char text[96];
  va_list args;
  va_start(args, format);
  vsnprintf(text, sizeof(text), format, args);
  va_end(args);
  Serial.print(text);
}
int failures = 0;

bool readDeviceId() {
  uint8_t id[2];
  return relay.protocol().readCommand(relay.address(), CMD_GET_DEVICE_ID, id, 2) &&
         (id[0] | (id[1] << 8)) == UE0161_DEVICE_ID;
}

bool setRelay(bool on) {
  bool state = !on;
  const bool sent = relay.set(on, &state);
  delay(SETTLE_MS);
  return sent && state == on;
}

bool relayReadsOff() {
  bool state = true;
  return relay.readState(state) && !state;
}

void report(const char *name, bool ok) {
  Serial.print(ok ? "  OK    " : "  FAIL  ");
  Serial.println(name);
  if (!ok) ++failures;
}

// A closed contact connects its pin to COM, which is wired to GND.
bool noClosed() { return digitalRead(NO_PIN) == LOW; }
bool ncClosed() { return digitalRead(NC_PIN) == LOW; }

bool contactsAre(bool energized) {
  const bool ok = noClosed() == energized && ncClosed() != energized;
  if (!ok) {
    say("        read NO=%s NC=%s\n", noClosed() ? "closed" : "open",
                  ncClosed() ? "closed" : "open");
  }
  return ok;
}

// RELAY_IN_PIN stays high impedance except while testing it. The short low pulse
// discharges the 1 uF capacitor on the line. On RP2350 the input buffer must also
// be off, or the pin holds the line near 2 V and keeps the relay energized.
void releaseRelayInput() {
  pinMode(RELAY_IN_PIN, OUTPUT);
  digitalWrite(RELAY_IN_PIN, LOW);
  delay(10);
  pinMode(RELAY_IN_PIN, INPUT);
#if defined(ARDUINO_ARCH_RP2040)
  gpio_set_input_enabled(RELAY_IN_PIN, false);
#endif
  delay(SETTLE_MS);
}

bool testBus(uint32_t clockHz) {
  relay.bus().setClock(clockHz);
  int errors = 0;
  for (int i = 0; i < I2C_READS; ++i) {
    if (!readDeviceId()) ++errors;
  }
  if (errors) say("        %d of %d reads failed\n", errors, I2C_READS);
  return errors == 0;
}

bool waitForContact(bool closed) {
  const uint32_t start = millis();
  while (millis() - start < BUTTON_TIMEOUT_MS) {
    if (noClosed() == closed) {
      delay(SETTLE_MS);
      if (noClosed() == closed) return true;
    }
  }
  return false;
}

void runTest() {
  failures = 0;
  Serial.println("\n=== UE0161 pin test ===");

  Serial.println("1. VIN, GND, SDA, SCL");
  if (!relay.begin() || relay.deviceInfo().deviceId != UE0161_DEVICE_ID) {
    report("UE0161 found", false);
    Serial.println("Check power, SDA/SCL and that the SWD programmer is disconnected.");
    return;
  }
  report("UE0161 found", true);
  say("        address 0x%02X\n", relay.address());
  report("200 reads at 100 kHz", testBus(100000));
  report("200 reads at 400 kHz", testBus(400000));
  relay.bus().setClock(100000);

  Serial.println("2. Relay output (PB5) and contacts COM, NO, NC");
  bool onOk = true;
  bool offOk = true;
  for (int i = 0; i < RELAY_CYCLES; ++i) {
    onOk &= setRelay(true) && contactsAre(true);
    offOk &= setRelay(false) && contactsAre(false);
  }
  report("relay ON: NO closed, NC open", onOk);
  report("relay OFF: NO open, NC closed", offOk);
  report("state reads off", relayReadsOff());

  Serial.println("3. External RELAY input");
  pinMode(RELAY_IN_PIN, OUTPUT);
  digitalWrite(RELAY_IN_PIN, HIGH);
  delay(SETTLE_MS);
  report("input high energizes the relay", contactsAre(true));
  releaseRelayInput();
  report("input released de-energizes it", contactsAre(false));

  Serial.println("4. RST pad (PF2/NRST)");
  const bool wasOn = setRelay(true) && contactsAre(true);
  pinMode(RST_PIN, OUTPUT);
  digitalWrite(RST_PIN, LOW);
  delay(10);
  pinMode(RST_PIN, INPUT);  // the PY32 has its own pull-up
  delay(100);
  report("RST low resets the module and releases the relay",
         wasOn && contactsAre(false) && relayReadsOff());

  Serial.println("5. Button S2");
  Serial.println("   Press and hold the button...");
  const bool pressed = waitForContact(true);
  report("button energizes the relay", pressed);
  if (pressed) {
    Serial.println("   Release it...");
    report("releasing de-energizes it", waitForContact(false));
  }

  if (failures == 0) {
    Serial.println("RESULT: all pins OK");
  } else {
    say("RESULT: %d check(s) failed\n", failures);
  }
}

void setup() {
  pinMode(RST_PIN, INPUT);  // until now the master may have been holding RST low
  Serial.begin(115200);
  while (!Serial && millis() < 5000) delay(10);

  pinMode(NO_PIN, INPUT_PULLUP);
  pinMode(NC_PIN, INPUT_PULLUP);
  releaseRelayInput();

  delay(100);  // let the module boot
  relay.setClock(100000);
  relay.beginRecovered(SDA_PIN, SCL_PIN);
  runTest();
}

void loop() {
  if (!Serial.available()) return;
  delay(20);
  while (Serial.available()) Serial.read();
  runTest();
}
