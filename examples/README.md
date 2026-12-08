# DevLab_Relay examples

| Example | Purpose |
|---|---|
| `relay/relayControl` | Switch the relay on, off and toggle it, reading the state back after each command. |
| `relay/relayConsole` | Control a relay from the Serial Monitor, including its address and factory reset. |
| `relay/testPins` | UE0161 only: check power, I2C, the contacts, the RELAY input, RST and the button. Its header lists the wiring. |
| `i2c/changeAddress` | Scan the bus and change the I2C address of a relay module (factory `0x28` or `0x3B`). |

All examples verify the Device ID before sending any command.
