#include "DevLab_Relay.h"

/* UE0161 commands that are not part of the shared protocol. */
static constexpr uint8_t CMD_SET_AUTO_MODE = 0x80U;
static constexpr uint8_t CMD_GET_AUTO_MODE = 0x81U;
static constexpr uint8_t CMD_SET_ON_THRESHOLD = 0x82U;
static constexpr uint8_t CMD_GET_ON_THRESHOLD = 0x83U;
static constexpr uint8_t CMD_SET_OFF_THRESHOLD = 0x84U;
static constexpr uint8_t CMD_GET_OFF_THRESHOLD = 0x85U;
static constexpr uint8_t CMD_GET_ANALOG_PERCENT = 0x86U;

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

uint8_t DevLab_Relay::findDevices(uint8_t *list, uint8_t maxCount) {
    uint8_t count = 0U;
    if (!_busReady) return count;
    for (uint8_t address = 0x08U; address <= 0x77U && count < maxCount; ++address) {
        DevLabDDP::DeviceInfo info;
        if (_bus.ping(address) && _relayMaster.identify(address, info) && isRelay(info.deviceId)) {
            list[count++] = address;
        }
    }
    return count;
}

bool DevLab_Relay::locate() {
    if (_address != AUTO_ADDRESS && connect(_address)) return true;

    /* Adopt a relay found on the bus only when there is no ambiguity. */
    uint8_t found[2];
    return findDevices(found, 2U) == 1U && connect(found[0]);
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

bool DevLab_Relay::changeAddress(uint8_t newAddress) {
    if (!_verified) return false;
    if (newAddress == _address) return true;
    if (!_ddp->setI2cAddress(_address, newAddress)) return false;
    _address = newAddress;
    return true;
}

bool DevLab_Relay::readAddress(uint8_t &reportedAddress) {
    return _verified && _ddp->getI2cAddress(_address, reportedAddress);
}

bool DevLab_Relay::usingStoredAddress(bool &stored) {
    uint8_t value = 0;
    if (!_verified || !_ddp->readCommand(_address, CMD_GET_I2C_STATUS, &value, 1U)) return false;
    stored = value != 0U;
    return true;
}

bool DevLab_Relay::resetFactoryAddress() {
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

bool DevLab_Relay::supportsPads() const {
    return _verified && _info.deviceId == UE0161_ID &&
           (_info.capabilities & DDP_CAP_ANALOG_INPUT) != 0U;
}

bool DevLab_Relay::supportsAutoMode() const {
    return supportsPads() &&
           (_info.firmwareMajor > 1U || (_info.firmwareMajor == 1U && _info.firmwareMinor >= 3U));
}

bool DevLab_Relay::readByte(uint8_t command, uint8_t &value) {
    return _ddp->readCommand(_address, command, &value, 1U);
}

/* Two-byte setting: the command, then the value. */
bool DevLab_Relay::writeSetting(uint8_t command, uint8_t value) {
    uint8_t response = 0;
    if (!readByte(command, response) || (response & 0x0FU) != DDP_STATUS_OK) return false;
    if (!readByte(value, response)) return false;
    delay(40U);  // the module writes its flash
    return (response & 0x0FU) == DDP_STATUS_OK;
}

bool DevLab_Relay::readAnalog(uint16_t &value) {
    uint8_t data[2];
    if (!supportsPads() || !_ddp->readCommand(_address, CMD_READ_ADC0, data, 2U)) return false;
    const uint16_t raw = (uint16_t)data[0] | ((uint16_t)data[1] << 8);
    if (raw > 4095U) return false;  // ADC failure
    value = raw;
    return true;
}

bool DevLab_Relay::readAnalogPercent(uint8_t &percent) {
    uint8_t value = 0;
    if (!supportsAutoMode() || !readByte(CMD_GET_ANALOG_PERCENT, value) || value > 100U) return false;
    percent = value;
    return true;
}

bool DevLab_Relay::readRx(bool &high) {
    uint8_t value = 0;
    if (!supportsPads() || !readByte(CMD_READ_GPIO1, value)) return false;
    high = value != 0U;
    return true;
}

bool DevLab_Relay::setThresholds(uint8_t onPercent, uint8_t offPercent) {
    if (onPercent > 100U || offPercent > 100U || onPercent == offPercent) return false;
    bool automatic = false;
    if (!readAutoMode(automatic)) return false;
    /* Pause it so the module never acts on a half-written pair. */
    if (automatic && !setAutoMode(false)) return false;
    if (!writeSetting(CMD_SET_ON_THRESHOLD, onPercent) ||
        !writeSetting(CMD_SET_OFF_THRESHOLD, offPercent)) return false;
    return !automatic || setAutoMode(true);
}

bool DevLab_Relay::readThresholds(uint8_t &onPercent, uint8_t &offPercent) {
    return supportsAutoMode() && readByte(CMD_GET_ON_THRESHOLD, onPercent) &&
           readByte(CMD_GET_OFF_THRESHOLD, offPercent);
}

bool DevLab_Relay::setAutoMode(bool enabled) {
    return supportsAutoMode() && writeSetting(CMD_SET_AUTO_MODE, enabled ? 1U : 0U);
}

bool DevLab_Relay::readAutoMode(bool &enabled) {
    uint8_t value = 0;
    if (!supportsAutoMode() || !readByte(CMD_GET_AUTO_MODE, value)) return false;
    enabled = value != 0U;
    return true;
}
