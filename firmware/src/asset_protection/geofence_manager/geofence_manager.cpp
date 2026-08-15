#include "asset_protection/geofence_manager/geofence_manager.h"

namespace ap {

GeofenceManager::GeofenceManager() {}

GeofenceManager::Zone GeofenceManager::feedPosition(const geo::Location& pos) {
    if (!_cfg.deployment.isReasonable() || !pos.isReasonable()) {
        // A latched breach persists across GPS cold-start / UNKNOWN position;
        // only an explicit operator re-arm clears it.
        if (_zone != Zone::BREACH) _zone = Zone::UNKNOWN;
        _lastDistanceM = -1.0;
        return _zone;
    }

    _lastDistanceM = geo::distanceMeters(_cfg.deployment, pos);
    if (_lastDistanceM < 0.0) {
        _zone = Zone::UNKNOWN;
        return _zone;
    }

    if (_lastDistanceM > _cfg.radiusM) {
        _zone = Zone::BREACH; // breach latches immediately
        _insideCount = 0;
        return _zone;
    }

    // Inside (with margin hysteresis): a breach needs `clearSamples` consecutive
    // inside samples to clear; a non-breached node turns INSIDE immediately.
    const double clearRadius = _cfg.radiusM - _cfg.hysteresisMarginM;
    if (_lastDistanceM <= clearRadius) {
        if (_insideCount < 255) ++_insideCount;
        if (_insideCount >= _cfg.clearSamples) {
            _zone = Zone::INSIDE;
        } else if (_zone == Zone::BREACH) {
            _zone = Zone::BREACH; // hold during clear hysteresis
        } else {
            _zone = Zone::INSIDE;
        }
    } else {
        _insideCount = 0;
        if (_zone == Zone::BREACH) {
            _zone = Zone::BREACH; // oscillating in the margin: keep latched
        } else {
            _zone = Zone::INSIDE;
        }
    }
    return _zone;
}

} // namespace ap
