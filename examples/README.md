# DevLab_Relay examples

| Example | Purpose |
|---|---|
| `relay/relayControl` | Switch the relay on, off and toggle it, reading the state back after each command. |
| `relay/relayConsole` | Control a relay from the Serial Monitor, including its address and factory reset. |
| `relay/testPins` | UE0161 only: check power, I2C, the contacts, the RELAY input, RST and the button. Its header lists the wiring. |
| `relay/relayUart` | UE0161 (firmware 1.1): control the relay over I2C and check it against the UART status. |
| `relay/commandMenu` | UE0161: menu with every I2C command, showing the bytes sent and received. |
| `relay/testAux` | UE0161 (firmware 1.2): test the AN_SIG and RX pads. |
| `relay/autoMode` | UE0161 (firmware 1.3): let the module switch the relay from AN_SIG. |
| `relay/uartCommands` | UE0161 (firmware 1.4): control the module over UART from the Serial Monitor. |

All examples verify the Device ID before sending any command.

## Address examples

| Example | Purpose |
|---|---|
| `i2c/findModule` | Find the modules on the bus and reconnect if the address changes. |
| `i2c/changeAddress` | Serial commands `scan`, `use <hex>`, `change <hex>`, `reset`, `read`, `info`. |

## Standard examples

Every DevLab library has these five (see `ARDUINO_LIBRARY_STANDARD.md`):

| Example | Purpose |
|---|---|
| `relay/basic` | The shortest useful read or action, with a connection check. |
| `i2c/findModule` | Find the module at any address and reconnect if it is unplugged. |
| `i2c/changeAddress` | Serial commands `scan`, `use <hex>`, `change <hex>`, `reset`, `read`, `info`. |
| `digital/resetPin` | Reset the module from a board pin wired to its RST pin (active LOW). Type `r` in Serial. |
| `advanced/multiRelay` | Several modules at once; every new module gets the next free address from `0x40`. |

Every example sets `RST_PIN` as `INPUT` in `setup()`, so the RST wire can stay
connected: Pulsar RP2350A D3 (GPIO16), other RP2040/RP2350 GPIO16, ESP32 GPIO4,
STM32 PB0, AVR D3.
