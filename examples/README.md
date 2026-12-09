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
| `i2c/changeAddress` | Scan the bus and change the I2C address of a relay module (factory `0x28` or `0x3B`). |

All examples verify the Device ID before sending any command.
