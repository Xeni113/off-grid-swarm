#ifndef ASSET_PROTECTION_MOVEMENT_ANALYZER_H
#define ASSET_PROTECTION_MOVEMENT_ANALYZER_H

#include <cstddef>
#include <cstdint>

// ---------------------------------------------------------------------------
// IMU-based movement classifier for theft / anchor-failure / drift detection.
//
// Input: one motion sample per wake cycle:
//   motion_g  = |accel|/9.81 - 1   (0 = perfectly static, ~0.05-0.2 in waves)
//   tilt_deg  = current tilt from vertical (degrees)
//   now_ms    = monotonic time
//
// Output: a MovementState plus one-shot event flags:
//   RAPID_RELOCATION   - sustained transport signature (land vehicle)
//   PROLONGED_DISPLACEMENT - transport/motion sustained for a long window
//
// Thresholds are deliberately configurable (see setThresholds) so field trials
// can tune them; the defaults below are documented in README.md and must be
// revisited with real IMU data from trial T1/T3.
// ---------------------------------------------------------------------------

namespace ap {

class MovementAnalyzer {
public:
    enum class MovementState : uint8_t {
        STATIONARY = 0,  // calm: buoy riding at anchor, no transport
        VIBRATING = 1,   // short bursts of high-frequency motion
        MOVING = 2,      // sustained moderate motion (waves, towing)
        TRANSPORTED = 3, // sustained strong motion (land vehicle / rough tow)
    };

    enum EventFlag : uint8_t {
        EVENT_NONE = 0,
        EVENT_RAPID_RELOCATION = 0x01,      // transport signature detected
        EVENT_PROLONGED_DISPLACEMENT = 0x02 // transported for >= PROLONGED_WINDOW_MS
    };

    struct Thresholds {
        float vibrationG = 0.15f;    // |motion| above this = vibration
        float movingG = 0.05f;       // sustained |motion| above this = moving
        uint32_t vibrationWindowMs = 5000;  // window for the vibration ratio
        float vibrationRatio = 0.5f;        // fraction of window samples above vibrationG
        uint32_t transportWindowMs = 60000; // window for the transport ratio
        float transportRatio = 0.6f;        // fraction above vibrationG in transport window
        uint32_t clearWindowMs = 10000;     // calm required to drop back to STATIONARY
        uint32_t prolongedDisplacementMs = 900000; // 15 min transported = PROLONGED
    };

    MovementAnalyzer();

    void setThresholds(const Thresholds& t) { _t = t; }
    const Thresholds& thresholds() const { return _t; }

    // Feed one motion sample. Returns the resulting state.
    MovementState feed(float motionG, float tiltDeg, uint32_t nowMs);

    // One-shot event flags since the last feed() (clear-on-read).
    uint8_t takeEvents() {
        uint8_t e = _events;
        _events = EVENT_NONE;
        return e;
    }

    MovementState state() const { return _state; }
    uint32_t transportedSinceMs() const { return _transportedSinceMs; }

private:
    MovementState _state = MovementState::STATIONARY;
    Thresholds _t;
    uint8_t _events = EVENT_NONE;

    // Rolling sample ring (no heap)
    static constexpr size_t RING_SIZE = 64;
    struct Sample { uint32_t tMs; float motionG; };
    Sample _ring[RING_SIZE];
    size_t _ringLen = 0;
    size_t _ringHead = 0;

    uint32_t _vibCount = 0;
    uint32_t _vibWindowStartMs = 0;
    uint32_t _transportedSinceMs = 0;
    uint32_t _calmSinceMs = 0;

    void pushSample(uint32_t tMs, float motionG);
    float motionRatioInWindow(uint32_t nowMs, uint32_t windowMs, bool strong) const;
};

} // namespace ap

#endif // ASSET_PROTECTION_MOVEMENT_ANALYZER_H
