#ifndef POWER_MANAGER_H
#define POWER_MANAGER_H

#include "hal_interface.h"

#if defined(TARGET_ESP32)
#include <Arduino.h>
#else
#include "mocks/Arduino.h"
#endif

#include <cstdint>
#include <array>
#include <algorithm>

// Energy classification thresholds (LiFePO4, configurable, per POWER_MANAGEMENT.md).
// CONSERVE and CRITICAL exit at 3.15 V; BROWNOUT_GUARD exits at 3.10 V.
constexpr float ENERGY_HEALTHY_V = 3.25f;
constexpr float ENERGY_CONSERVE_ENTER_V = 3.10f;
constexpr float ENERGY_CRITICAL_ENTER_V = 3.00f;
constexpr float ENERGY_CRITICAL_EXIT_V = 3.15f;
constexpr float ENERGY_GUARD_ENTER_V = 3.00f;
constexpr float ENERGY_GUARD_EXIT_V = 3.10f;

class PowerManager {
public:
    enum class EnergyLevel : uint8_t {
        HEALTHY,        // normal/alarm duty
        CONSERVE,       // 900 s reporting, alarms only forwarded
        CRITICAL,       // 3600 s wake, no TX, no forwarding
        BROWNOUT_GUARD  // timer wake only, VEXT/radio/flash off
    };

private:
    mutable float _batteryVoltage = 0.0f;
    uint8_t _batteryPercentage = 0;
    float _solarVoltage = 0.0f;
    bool _peripheralPowerState = false;
    mutable EnergyLevel _energyLevel = EnergyLevel::HEALTHY;

    // Help calibrate ADC to voltage conversions
    const float ADC_CALIBRATION_BATTERY = 6.2f / 4095.0f; // 100k/100k voltage divider on ESP32 12-bit ADC (3.1V FSR)
    const float ADC_CALIBRATION_SOLAR = 9.3f / 4095.0f;   // 200k/100k voltage divider for higher solar panel voltages

    // Median-filtered battery ADC sample (8 samples, 20 ms settle)
    float readFilteredBatteryVoltage() const;

public:
    PowerManager();

    // Initialize ADC configurations and control pins
    bool begin();

    // Enable/Disable power supply to peripheral sensors (E22 LoRa, MPU6050, Ultrasonic, BMP280)
    void setPeripheralPower(bool enable);

    // Read analog sensor voltages
    float getBatteryVoltage() const;
    uint8_t getBatteryPercentage();
    float getSolarVoltage();

    // Check if solar panel is actively charging (solar voltage > battery voltage)
    bool isCharging();

    // Prepare board and peripherals for deep sleep and enter low-power state
    void enterDeepSleep(uint32_t sleepDurationMs, int wakeGpio = -1);

    // ---- Energy classification (stateless, testable) ----
    static EnergyLevel classifyEnergy(float voltage);

    // Classify with hysteresis to prevent threshold-flapping reset loops
    static EnergyLevel classifyEnergyWithHysteresis(EnergyLevel current, float voltage);

    // Measure (filtered) and classify current energy level
    EnergyLevel getEnergyLevel() const;

    // Shortcut: is transmission/forwarding permitted at this level?
    static bool canTransmit(EnergyLevel level) {
        return level == EnergyLevel::HEALTHY || level == EnergyLevel::CONSERVE;
    }
};

#endif // POWER_MANAGER_H
