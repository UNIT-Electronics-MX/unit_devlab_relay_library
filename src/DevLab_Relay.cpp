#include "DevLab_Relay.h"

bool DevLab_Relay::connect(uint8_t address) {
    _verified = false;
    DevLabDDP::DeviceInfo info;
    if (!_busReady || !_relayMaster.identify(address, info) || !isRelay(info.deviceId)) return false;

    const bool ue0161 = info.deviceId == UE0161_ID;
    _ddp = ue0161 ? &_ue0161Master : &_relayMaster;
    _factoryAddress = ue0161 ? UE0161_ADDRESS : DEFAULT_ADDRESS;
    _address = address;
    _info = info;
    return (_verified = true);
}

void DevLab_Relay::setClock(uint32_t clock) {
    _clock = clock;
    _bus.setClock(clock);
}

bool DevLab_Relay::detect() {
    if (_address != AUTO_ADDRESS) return connect(_address);
    return connect(DEFAULT_ADDRESS) || connect(UE0161_ADDRESS);
}

bool DevLab_Relay::begin() {
    _verified = false;
    _bus.setClock(_clock);
    _busReady = _bus.begin();
    return detect();
}

bool DevLab_Relay::begin(uint8_t sdaPin, uint8_t sclPin, uint32_t clock) {
    _verified = false;
    _clock = clock;
    _bus.setClock(_clock);
    _busReady = _bus.begin(sdaPin, sclPin);
    return detect();
}

bool DevLab_Relay::beginRecovered(uint8_t sdaPin, uint8_t sclPin, uint32_t timeoutUs, bool restart) {
    _verified = false;
    _bus.setClock(_clock);
    _busReady = _bus.beginRecovered(sdaPin, sclPin, timeoutUs, restart);
    return detect();
}

void DevLab_Relay::printInfo(Print &out) const {
    DevLabDDP::printDeviceInfo(out, _address, _info, _ddp->expectedDeviceId());
}

bool DevLab_Relay::on(bool *state) {
    return _verified && _ddp->relayOn(_address, state);
}

bool DevLab_Relay::off(bool *state) {
    return _verified && _ddp->relayOff(_address, state);
}

bool DevLab_Relay::toggle(bool *state) {
    return _verified && _ddp->relayToggle(_address, state);
}

bool DevLab_Relay::set(bool enabled, bool *state) {
    return enabled ? on(state) : off(state);
}

bool DevLab_Relay::readState(bool &state) {
    return _verified && _ddp->readRelay(_address, state);
}

/* The module reboots after an address change, a factory reset or a restart. */
static constexpr uint16_t RESTART_MS = 300U;

bool DevLab_Relay::verifyAfterRestart() {
    delay(RESTART_MS);
    return (_verified = _ddp->matchesExpectedDevice(_address, &_info));
}

bool DevLab_Relay::setAddress(uint8_t newAddress) {
    if (!_verified) return false;
    if (newAddress == _address) return true;
    if (!_ddp->setI2cAddress(_address, newAddress)) return false;
    _address = newAddress;
    return true;
}

bool DevLab_Relay::readAddress(uint8_t &reportedAddress) {
    return _verified && _ddp->getI2cAddress(_address, reportedAddress);
}

bool DevLab_Relay::usesStoredAddress(bool &stored) {
    uint8_t value = 0;
    if (!_verified || !_ddp->readCommand(_address, CMD_GET_I2C_STATUS, &value, 1U)) return false;
    stored = value != 0U;
    return true;
}

bool DevLab_Relay::factoryReset() {
    if (!_verified) return false;
    if (_address != _factoryAddress && _ddp->ping(_factoryAddress)) return false;

    /* The delay covers the flash write. */
    uint8_t response = 0;
    if (!_ddp->readCommand(_address, CMD_RESET_FACTORY, &response, 1U, 50U) ||
        (response & 0x0FU) != RESP_FACTORY_RESET) return false;

    /* The module keeps answering at the old address until it restarts. */
    if (!_ddp->reset(_address)) return false;
    _address = _factoryAddress;
    return verifyAfterRestart();
}

bool DevLab_Relay::restart() {
    return _verified && _ddp->reset(_address) && verifyAfterRestart();
}
