#ifndef DEVLAB_RELAY_H
#define DEVLAB_RELAY_H

#pragma once

#include "DevLabDDP.h"
#include "DevLabDDPConsole.h"
#include "DevLab_I2C_Orchestrator.h"

class DevLab_Relay
{
public:
    /* The module model is detected from its Device ID, so one class serves every
     * relay module. With AUTO_ADDRESS (the default) begin() looks for a relay at
     * the factory addresses. Pass an address if you changed it, or to choose
     * between several modules. */
    static constexpr uint8_t AUTO_ADDRESS = 0x00U;
    static constexpr uint8_t DEFAULT_ADDRESS = 0x28U;

    explicit DevLab_Relay(TwoWire &wire = Wire, uint8_t address = AUTO_ADDRESS, uint32_t clock = 400000UL)
    : _bus(wire, clock), _relayMaster(_bus, DevLabDDP::DEVICE_RELAY),
      _ue0161Master(_bus, UE0161_ID), _address(address), _clock(clock) {}

    bool begin();
    bool begin(uint8_t sdaPin, uint8_t sclPin, uint32_t clock = 400000UL);
    bool beginRecovered(uint8_t sdaPin, uint8_t sclPin, uint32_t timeoutUs = 20000, bool restart = false);
    /* I2C speed. Call it before begin(); the default is 400 kHz. */
    void setClock(uint32_t clock);
    /* Switch to the relay at another address, on the bus already started. */
    bool connect(uint8_t address);
    static bool isRelay(uint16_t deviceId) {
        return deviceId == DevLabDDP::DEVICE_RELAY || deviceId == UE0161_ID;
    }

    /* Each command returns false on an I2C error. When `state` is given it
     * receives the relay state reported by the module (true = on). */
    bool on(bool *state = nullptr);
    bool off(bool *state = nullptr);
    bool toggle(bool *state = nullptr);
    bool set(bool enabled, bool *state = nullptr);
    bool readState(bool &state);

    /* I2C address, stored in the module's flash. Changing it or restoring the
     * factory one restarts the module, which turns the relay off. Both fail if
     * another device already answers at the destination address. */
    bool setAddress(uint8_t newAddress);
    bool readAddress(uint8_t &reportedAddress);
    bool usesStoredAddress(bool &stored);
    bool factoryReset();
    bool restart();
    uint8_t factoryAddress() const { return _factoryAddress; }

    bool busReady() const { return _busReady; }
    bool isConnected() const { return _verified; }
    uint8_t address() const { return _address; }
    const DevLabDDP::DeviceInfo &deviceInfo() const { return _info; }
    void printInfo(Print &out = Serial) const;

    DevLabDDP::Master &protocol() { return *_ddp; }
    DevLab_I2C_Orchestrator &bus() { return _bus; }

private:
    static constexpr uint16_t UE0161_ID = 0x011BU;
    static constexpr uint8_t UE0161_ADDRESS = 0x3BU;

    bool detect();
    bool verifyAfterRestart();

    DevLab_I2C_Orchestrator _bus;
    DevLabDDP::Master _relayMaster;
    DevLabDDP::Master _ue0161Master;
    DevLabDDP::Master *_ddp = &_relayMaster;  // the one matching the module found
    uint8_t _address;
    uint32_t _clock;
    uint8_t _factoryAddress = DEFAULT_ADDRESS;
    bool _busReady = false;
    bool _verified = false;
    DevLabDDP::DeviceInfo _info;
};

#endif
