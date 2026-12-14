# DevLab_Relay

Arduino library for the I2C relay modules using the DevLab Device Protocol
(DDP) over I2C.

`DevLab_Relay` recognizes the module by its Device ID, so the same code works
with every relay module:

| Module | Device ID | Factory address |
|---|---|---|
| I2C relay | `0x0108` | `0x28` |
| UE0161 | `0x011B` | `0x3B` |

By default `begin()` looks for a relay at `0x28` and then at `0x3B`. Pass an
address to the constructor if you changed it, or if several relays share the bus.

---

# Features

- Device identification (`0x0108` or `0x011B`) before any command
- `on()`, `off()`, `toggle()` and `set(bool)` with the resulting state returned
- `readState()` to query the relay at any time
- I2C address reassignment (`0x08` to `0x77`), factory reset and restart
- Bus recovery (`beginRecovered`) for a slave left mid-transaction
- Supports custom I2C pins and clock speed

---

# Supported Interfaces

| Interface | Support Status |
|---|---|
| I2C | Supported |

---

# Installation

1. Open Arduino IDE
2. Go to `Sketch -> Library Manager -> Search DevLab_Relay...`
3. Click on Install (the `DevLabDDP` and `DevLab_Interface` dependencies are
   installed with it; otherwise install them manually)
4. Compile and upload the examples

---

# Quick Start Example

```cpp
#include <Arduino.h>
#include <Wire.h>
#include <DevLab_Relay.h>

DevLab_Relay relay;

void setup() {
  Serial.begin(115200);
  // ESP32: 6/7. RP2040/RP2350: 24/25 (Pulsar) or 12/13.
  if (!relay.beginRecovered(6, 7)) {
    Serial.println("Relay module not found");
    return;
  }
  relay.on();
}

void loop() {
  bool state;
  if (relay.toggle(&state)) {
    Serial.println(state ? "ON" : "OFF");
  }
  delay(2000);
}
```

---

# Automatic mode (UE0161, firmware 1.3)

```cpp
relay.setThresholds(70, 30);  // energize at 70 %, release at 30 %
relay.setAutoMode(true);      // the module keeps doing it on its own
```

With `on` below `off` it works the other way round. The settings stay in the
module's flash, so the relay can energize again after a reset. `on()`, `off()`
and `toggle()` return to manual mode. Keep AN_SIG between GND and VSYS (about
3 V), and do not enable the mode with the pad floating.

---

# UE0161 notes

The module needs 5 V on VIN, and it has no SDA or SCL pull-up resistors of its
own. Its button and external RELAY input also drive the coil, but the module
cannot sense them, so `readState()` only reports what was requested over I2C.

---

# API

| Method | Description |
|---|---|
| `DevLab_Relay(wire, address, clock)` | Create the object (default `Wire`, automatic address, 400 kHz). |
| `begin()` / `begin(sda, scl, clock)` | Start the bus, find the relay and verify it. |
| `setClock(hz)` | I2C speed, before `begin` (default 400 kHz). |
| `connect(address)` | Switch to the relay at another address. |
| `beginRecovered(sda, scl, timeoutUs, restart)` | Same, clearing a stuck bus first. |
| `on(&state)` / `off(&state)` / `toggle(&state)` | Send the command; `state` is optional. |
| `set(enabled, &state)` | `on` or `off` depending on `enabled`. |
| `readState(state)` | Read the current relay state (`true` = on). |
| `restart()` | Restart the module. The relay turns off. |
| `readAnalog(value)` / `readAnalogPercent(pct)` | UE0161: AN_SIG level. |
| `readRx(high)` | UE0161: level of the RX pad. |
| `setThresholds(on, off)` / `readThresholds(on, off)` | UE0161: automatic mode limits, 0 to 100 %. |
| `setAutoMode(enabled)` / `readAutoMode(enabled)` | UE0161: let the module drive the relay from AN_SIG. |
| `supportsPads()` / `supportsAutoMode()` | Whether the module found has the feature. |
| `isConnected()` / `busReady()` | Result of the last `begin`. |
| `deviceInfo()` / `printInfo(out)` | Identity reported by the module. |
| `protocol()` / `bus()` | Access the underlying DDP master and I2C bus. |

All commands return `false` on an I2C error or if `begin` has not verified the
device.

---

# Address management

These methods are the same in every DevLab library.

| Method | Description | Writes to the module |
| --- | --- | --- |
| `address()` | Address this object talks to. | No |
| `connect(address)` | Talk to the relay module at that address. | No |
| `findDevices(list, maxCount)` | Addresses of the modules of this type; returns how many. | No |
| `locate()` | Try the current address, otherwise search. Fails if there are zero or several. | No |
| `readAddress(address)` | Address reported by the module. | No |
| `usingStoredAddress(stored)` | Whether the address comes from flash. | No |
| `changeAddress(newAddress)` | Store a new address (`0x08` to `0x77`). | Yes |
| `resetFactoryAddress()` | Restore the factory address. | Yes |
| `restart()` | Restart the module. | No |

See the `i2c/findModule` and `i2c/changeAddress` examples.

Old names still work but are deprecated: `setAddress()` is now `changeAddress()`, `factoryReset()` is now `resetFactoryAddress()`, `usesStoredAddress()` is now `usingStoredAddress()`.

# License

MIT, see [LICENSE](LICENSE).
