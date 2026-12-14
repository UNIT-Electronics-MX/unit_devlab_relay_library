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
    /* Writes the addresses of the relay modules on the bus into list and
     * returns how many it found (at most maxCount). */
    uint8_t findDevices(uint8_t *list, uint8_t maxCount);
    /* Connects to the relay even if its address was changed: tries the current
     * address first and otherwise searches the bus. Returns false when no
     * relay, or more than one, is found. */
    bool locate();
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
    bool changeAddress(uint8_t newAddress);
    bool readAddress(uint8_t &reportedAddress);
    bool usingStoredAddress(bool &stored);
    bool resetFactoryAddress();
    bool restart();
    uint8_t factoryAddress() const { return _factoryAddress; }

    /* UE0161 only. All return false on a module or firmware without the feature.
     * Pads: AN_SIG as analog input and RX as digital input (firmware 1.2). */
    bool supportsPads() const;
    bool readAnalog(uint16_t &value);          // 0..4095, relative to VSYS
    bool readAnalogPercent(uint8_t &percent);  // 0..100 (firmware 1.3)
    bool readRx(bool &high);

    /* Automatic mode (firmware 1.3): the module switches the relay from AN_SIG.
     * onPercent > offPercent energizes as the signal rises; onPercent <
     * offPercent as it falls. The settings are kept in the module's flash.
     * on(), off() and toggle() leave automatic mode. */
    bool supportsAutoMode() const;
    bool setThresholds(uint8_t onPercent, uint8_t offPercent);
    bool readThresholds(uint8_t &onPercent, uint8_t &offPercent);
    bool setAutoMode(bool enabled);
    bool readAutoMode(bool &enabled);

    bool busReady() const { return _busReady; }
    bool isConnected() const { return _verified; }
    uint8_t address() const { return _address; }
    const DevLabDDP::DeviceInfo &deviceInfo() const { return _info; }
    void printInfo(Print &out = Serial) const;

    /* Old names, kept so existing sketches still build. */
    __attribute__((deprecated("use changeAddress()")))
    bool setAddress(uint8_t newAddress) { return changeAddress(newAddress); }
    __attribute__((deprecated("use resetFactoryAddress()")))
    bool factoryReset() { return resetFactoryAddress(); }
    __attribute__((deprecated("use usingStoredAddress()")))
    bool usesStoredAddress(bool &stored) { return usingStoredAddress(stored); }

    DevLabDDP::Master &protocol() { return *_ddp; }
    DevLab_I2C_Orchestrator &bus() { return _bus; }

private:
    static constexpr uint16_t UE0161_ID = 0x011BU;
    static constexpr uint8_t UE0161_ADDRESS = 0x3BU;

    bool detect();
    bool readByte(uint8_t command, uint8_t &value);
    bool writeSetting(uint8_t command, uint8_t value);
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
