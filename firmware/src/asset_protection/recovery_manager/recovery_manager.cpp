#include "asset_protection/recovery_manager/recovery_manager.h"

#include "hal_interface.h"

#if defined(TARGET_ESP32)
#include <Arduino.h>
#else
#include "mocks/Arduino.h"
#endif

namespace ap
{

    RecoveryManager::RecoveryManager() {}

    bool RecoveryManager::activate(Mode mode, uint32_t durationMs, EnergyGate gate,
                                   uint32_t nowMs)
    {
        if (mode == Mode::OFF)
        {
            deactivate();
            return true;
        }
        // Policy: BUZZER modes require the caller to have confirmed HEALTHY energy.
        if (gate == EnergyGate::HEALTHY_ONLY && mode != Mode::LED)
        {
            return false;
        }
        if (durationMs == 0)
            return false;

        _mode = mode;
        _expiresAtMs = nowMs + durationMs;
        _lastToggleMs = nowMs;
        _ledState = false;
        _buzzerState = false;
        applyHardware();
        return true;
    }

    void RecoveryManager::tick(uint32_t nowMs)
    {
        if (_mode == Mode::OFF)
            return;

        if (nowMs >= _expiresAtMs)
        {
            deactivate();
            return;
        }

        // Simple symmetric strobe: alternate every half period.
        if ((nowMs - _lastToggleMs) >= (_periodMs / 2))
        {
            _lastToggleMs = nowMs;
            _ledState = !_ledState;
            _buzzerState = !_buzzerState;
            applyHardware();
        }
    }

    uint32_t RecoveryManager::timeRemainingMs(uint32_t nowMs) const
    {
        if (_mode == Mode::OFF)
            return 0;
        return (nowMs >= _expiresAtMs) ? 0 : (_expiresAtMs - nowMs);
    }

    void RecoveryManager::applyHardware()
    {
#if defined(TARGET_ESP32)
        const bool ledOn = _mode == Mode::LED || _mode == Mode::LED_BUZZER;
        const bool buzOn = _mode == Mode::BUZZER || _mode == Mode::LED_BUZZER;
        digitalWrite(HAL::LED_STATUS, (ledOn && _ledState) ? HIGH : LOW);

// NOTE: No buzzer in V1 frozen hardware map. When a buzzer is added,
// assign a pin in hal_interface.h and uncomment the line below.
// TODO_HARDWARE_ASSIGNMENT_REQUIRED: buzzer pin
// digitalWrite(HAL::RECOVERY_BUZZER, (buzOn && _buzzerState) ? HIGH : LOW);
#else
        // Native: no hardware; state is observable for tests.
#endif
    }

} // namespace ap
