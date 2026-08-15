#include "asset_protection/tamper_manager/tamper_manager.h"

#include <cmath>

namespace ap {

namespace {
constexpr uint32_t ENCLOSURE_DEBOUNCE_MS = 2000;
}

TamperManager::TamperManager() {}

bool TamperManager::feedEnclosureSwitch(bool lidClosed, uint32_t nowMs) {
    if (lidClosed != _lastLidState) {
        _lastLidState = lidClosed;
        _lidStableSinceMs = nowMs;
        return false;
    }
    // Stable state: latch an OPEN event after the debounce window.
    if (!lidClosed && _lidStableClosed &&
        (nowMs - _lidStableSinceMs) >= ENCLOSURE_DEBOUNCE_MS) {
        _lidStableClosed = false;
        _flags |= TAMPER_ENCLOSURE_OPEN;
        return true;
    }
    if (lidClosed) _lidStableClosed = true; // re-armed when closed
    return false;
}

void TamperManager::feedMounting(bool contactMounted, float tiltDeg, uint32_t nowMs) {
    // If a contact switch is fitted, use it directly.
    if (contactMounted) {
        _mountDeviationSinceMs = 0;
        return;
    }
    // Otherwise use the IMU tilt heuristic: sustained deviation from the
    // configured mount tilt means the node was taken off its mount.
    const float deviation = std::fabs(tiltDeg - _mount.mountTiltDeg);
    if (deviation > _mount.mountTiltToleranceDeg) {
        if (_mountDeviationSinceMs == 0) _mountDeviationSinceMs = nowMs;
        if ((nowMs - _mountDeviationSinceMs) >= _mount.mountWindowMs) {
            _flags |= TAMPER_MOUNT_REMOVED;
        }
    } else {
        _mountDeviationSinceMs = 0;
    }
}

void TamperManager::feedMotion(float motionG, float tiltDeg, uint32_t nowMs) {
    // Enclosure and mounting evidence first (same IMU sample).
    feedMounting(false, tiltDeg, nowMs);

    _analyzer.feed(motionG, tiltDeg, nowMs);
    const uint8_t events = _analyzer.takeEvents();
    if (events & MovementAnalyzer::EVENT_RAPID_RELOCATION) {
        _flags |= TAMPER_MOVED;
    }
    if (events & MovementAnalyzer::EVENT_PROLONGED_DISPLACEMENT) {
        _flags |= TAMPER_PROLONGED;
    }
}

void TamperManager::clearFlags(uint8_t mask) {
    _flags &= static_cast<uint8_t>(~mask);
}

} // namespace ap
