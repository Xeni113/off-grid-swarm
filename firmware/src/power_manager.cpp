#include "power_manager.h"

PowerManager::PowerManager() {}

bool PowerManager::begin() {
#if defined(TARGET_ESP32)
    // Setup VEXT power switch pin
    pinMode(HAL::VEXT_CTRL, OUTPUT);
    digitalWrite(HAL::VEXT_CTRL, LOW); // Start with power off
    
    // Configure ADC resolution
    analogReadResolution(12); // 0 - 4095 range
#endif
    _peripheralPowerState = false;
    return true;
}

void PowerManager::setPeripheralPower(bool enable) {
    _peripheralPowerState = enable;
#if defined(TARGET_ESP32)
    // Pin active high controls the MOSFET switch powering the sensor rail
    digitalWrite(HAL::VEXT_CTRL, enable ? HIGH : LOW);
#else
    // Simulated power rail print
    Serial.print("[PowerManager] Vext peripheral rail set to: ");
    Serial.println(enable ? "ON" : "OFF");
#endif
    // Wait for power rail to stabilize
    delay(10);
}

float PowerManager::readFilteredBatteryVoltage() const {
#if defined(TARGET_ESP32)
    // 8 samples after 20 ms settle, median of the set (robust to ADC glitches).
    std::array<float, 8> samples = {};
    for (size_t i = 0; i < samples.size(); ++i) {
        samples[i] = (float)analogRead(HAL::BATTERY_ADC) * ADC_CALIBRATION_BATTERY;
        delay(2);
    }
    std::sort(samples.begin(), samples.end());
    float median = samples[samples.size() / 2];
    _batteryVoltage = median;
    return _batteryVoltage;
#else
    // Mock simulation: slow battery drain if no hardware is present
    static float mockBattery = 3.32f;
    mockBattery -= 0.0001f;
    if (mockBattery < 2.8f) mockBattery = 3.4f; // Reset loop
    _batteryVoltage = mockBattery;
    return _batteryVoltage;
#endif
}

float PowerManager::getBatteryVoltage() const {
    return readFilteredBatteryVoltage();
}

PowerManager::EnergyLevel PowerManager::classifyEnergy(float voltage) {
    if (voltage >= ENERGY_HEALTHY_V) return EnergyLevel::HEALTHY;
    if (voltage >= ENERGY_CONSERVE_ENTER_V) return EnergyLevel::CONSERVE;
    if (voltage >= ENERGY_CRITICAL_ENTER_V) return EnergyLevel::CRITICAL;
    return EnergyLevel::BROWNOUT_GUARD;
}

PowerManager::EnergyLevel PowerManager::classifyEnergyWithHysteresis(EnergyLevel current, float voltage) {
    switch (current) {
        case EnergyLevel::HEALTHY:
            // A fast drop below the CONSERVE floor lands in CRITICAL directly.
            if (voltage < ENERGY_CONSERVE_ENTER_V) return EnergyLevel::CRITICAL;
            if (voltage < ENERGY_HEALTHY_V) return EnergyLevel::CONSERVE;
            return EnergyLevel::HEALTHY;
        case EnergyLevel::CONSERVE:
            if (voltage < ENERGY_GUARD_ENTER_V) return EnergyLevel::BROWNOUT_GUARD;
            if (voltage < ENERGY_CONSERVE_ENTER_V) return EnergyLevel::CRITICAL;
            if (voltage >= ENERGY_HEALTHY_V) return EnergyLevel::HEALTHY;
            return EnergyLevel::CONSERVE;
        case EnergyLevel::CRITICAL:
            if (voltage < ENERGY_GUARD_ENTER_V) return EnergyLevel::BROWNOUT_GUARD;
            if (voltage >= ENERGY_CRITICAL_EXIT_V) return EnergyLevel::CONSERVE;
            return EnergyLevel::CRITICAL;
        case EnergyLevel::BROWNOUT_GUARD:
            if (voltage >= ENERGY_GUARD_EXIT_V) return EnergyLevel::CRITICAL;
            return EnergyLevel::BROWNOUT_GUARD;
    }
    return current;
}

PowerManager::EnergyLevel PowerManager::getEnergyLevel() const {
    _energyLevel = classifyEnergyWithHysteresis(_energyLevel, getBatteryVoltage());
    return _energyLevel;
}

uint8_t PowerManager::getBatteryPercentage() {
    float voltage = getBatteryVoltage();
    
    // LiFePO4 Battery Discharge Curve Interpolation (Cell nominal 3.2V, max 3.6V, cutoff 2.8V)
    if (voltage >= 3.40f) return 100;
    if (voltage >= 3.30f) return 90 - (3.40f - voltage) * (90 - 70) / (3.40f - 3.30f);
    if (voltage >= 3.25f) return 70 - (3.30f - voltage) * (70 - 40) / (3.30f - 3.25f);
    if (voltage >= 3.20f) return 40 - (3.25f - voltage) * (40 - 15) / (3.25f - 3.20f);
    if (voltage >= 3.10f) return 15 - (3.20f - voltage) * (15 - 5) / (3.20f - 3.10f);
    if (voltage >= 2.80f) return 5 - (3.10f - voltage) * (5 - 0) / (3.10f - 2.80f);
    return 0;
}

float PowerManager::getSolarVoltage() {
#if defined(TARGET_ESP32)
    int rawAdc = analogRead(HAL::SOLAR_ADC);
    _solarVoltage = (float)rawAdc * ADC_CALIBRATION_SOLAR;
#else
    // Mock simulation: daytime wave
    unsigned long t = millis();
    float timeFactor = sin((float)t / 60000.0f); // 1 minute period
    _solarVoltage = (timeFactor > 0) ? (timeFactor * 4.2f) : 0.0f; // up to 4.2V during mock day
#endif
    return _solarVoltage;
}

bool PowerManager::isCharging() {
    // Solar voltage must be higher than battery voltage (plus a diode drop ~0.3V)
    return getSolarVoltage() > (getBatteryVoltage() + 0.3f);
}

void PowerManager::enterDeepSleep(uint32_t sleepDurationMs, int wakeGpio) {
    // Make sure peripheral power rail is shut down before going to sleep to maximize battery savings
    setPeripheralPower(false);

#if defined(TARGET_ESP32)
    // Set timer wake up
    esp_sleep_enable_timer_wakeup((uint64_t)sleepDurationMs * 1000ULL);
    
    // Optional GPIO external wake up (e.g. MPU6050 interrupt line)
    if (wakeGpio >= 0) {
        esp_sleep_enable_ext0_wakeup((gpio_num_t)wakeGpio, 1); // wake up on high
    }
    
    Serial.println("[PowerManager] Entering ESP32 deep sleep now...");
    Serial.flush();
    esp_deep_sleep_start();
#else
    Serial.print("[PowerManager] [MOCK SLEEP] Sleeping for ");
    Serial.print(sleepDurationMs);
    Serial.println(" ms...");
    delay(10); // Mock sleep as quick delay for simulation purposes
#endif
}
