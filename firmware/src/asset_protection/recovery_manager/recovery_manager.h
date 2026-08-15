#ifndef ASSET_PROTECTION_RECOVERY_MANAGER_H
#define ASSET_PROTECTION_RECOVERY_MANAGER_H

#include <cstdint>

// ---------------------------------------------------------------------------
// Recovery beacon system.
//
// Modes (lowest power first):
//   OFF        - no beacon
//   LED        - strobe pattern on the recovery LED (~1-3 mA)
//   BUZZER     - periodic tone on the buzzer (~15-30 mA)
//   LED_BUZZER - both
//
// Power policy (per POWER_MANAGEMENT.md, the power manager owns TX/energy):
//   - LED mode is allowed at CONSERVE and above.
//   - BUZZER / LED_BUZZER require HEALTHY energy (buzzer current is large).
//   - Every activation is time-bounded (default 15 min) and auto-deactivates,
//     so a lost node cannot drain itself by beaconing forever.
//
// Activation sources: remote mesh command (RECOVER), local serial command, or
// an operator-held trigger at commissioning. No activation happens without an
// explicit authorized event.
// ---------------------------------------------------------------------------

namespace ap {

class RecoveryManager {
public:
    enum class Mode : uint8_t {
        OFF = 0,
        LED = 1,
        BUZZER = 2,
        LED_BUZZER = 3,
    };

    enum class EnergyGate : uint8_t {
        CONSERVE_OK = 0, // LED permitted
        HEALTHY_ONLY = 1 // buzzer requires HEALTHY
    };

    RecoveryManager();

    // Attempt to activate a mode. Returns false if the energy policy forbids it
    // or a higher mode is already active.
    bool activate(Mode mode, uint32_t durationMs, EnergyGate gate, uint32_t nowMs);

    // Call each loop tick. Handles strobe timing and auto-deactivation.
    void tick(uint32_t nowMs);

    Mode mode() const { return _mode; }
    bool isActive() const { return _mode != Mode::OFF; }
    uint32_t timeRemainingMs(uint32_t nowMs) const;

    void deactivate() {
        _mode = Mode::OFF;
        _lastToggleMs = 0;
        applyHardware();
    }

private:
    Mode _mode = Mode::OFF;
    uint32_t _expiresAtMs = 0;
    uint32_t _lastToggleMs = 0;
    bool _ledState = false;
    bool _buzzerState = false;
    uint32_t _periodMs = 500; // strobe period

    void applyHardware();
};

} // namespace ap

#endif // ASSET_PROTECTION_RECOVERY_MANAGER_H
