#include "asset_protection/movement_analyzer/movement_analyzer.h"

#include <cmath>

namespace ap {

MovementAnalyzer::MovementAnalyzer() {
    for (auto& s : _ring) {
        s.tMs = 0;
        s.motionG = 0.0f;
    }
}

void MovementAnalyzer::pushSample(uint32_t tMs, float motionG) {
    if (_ringLen < RING_SIZE) {
        _ring[_ringLen].tMs = tMs;
        _ring[_ringLen].motionG = motionG;
        ++_ringLen;
    } else {
        _ring[_ringHead].tMs = tMs;
        _ring[_ringHead].motionG = motionG;
        _ringHead = (_ringHead + 1) % RING_SIZE;
    }
}

float MovementAnalyzer::motionRatioInWindow(uint32_t nowMs, uint32_t windowMs,
                                            bool strong) const {
    const float threshold = strong ? _t.vibrationG : _t.movingG;
    const uint32_t start = (nowMs > windowMs) ? nowMs - windowMs : 0;
    uint32_t total = 0, hits = 0;
    for (size_t i = 0; i < _ringLen; ++i) {
        const Sample& s = _ring[i];
        if (s.tMs < start || s.tMs > nowMs) continue;
        ++total;
        if (std::fabs(s.motionG) > threshold) ++hits;
    }
    return (total > 0) ? (static_cast<float>(hits) / static_cast<float>(total)) : 0.0f;
}

MovementAnalyzer::MovementState MovementAnalyzer::feed(float motionG, float tiltDeg,
                                                        uint32_t nowMs) {
    (void)tiltDeg; // tilt is consumed by tamper_manager; classification is motion-only
    pushSample(nowMs, motionG);

    const float strongRatio = motionRatioInWindow(nowMs, _t.transportWindowMs, true);
    const float vibRatio = motionRatioInWindow(nowMs, _t.vibrationWindowMs, true);
    const float avgMotion = [&]() {
        const uint32_t start = (nowMs > _t.vibrationWindowMs)
                                   ? nowMs - _t.vibrationWindowMs : 0;
        float sum = 0.0f;
        uint32_t n = 0;
        for (size_t i = 0; i < _ringLen; ++i) {
            const Sample& s = _ring[i];
            if (s.tMs < start || s.tMs > nowMs) continue;
            sum += std::fabs(s.motionG);
            ++n;
        }
        return (n > 0) ? sum / static_cast<float>(n) : 0.0f;
    }();

    MovementState next = _state;

    // Transport signature: sustained strong motion.
    if (strongRatio >= _t.transportRatio) {
        if (_state != MovementState::TRANSPORTED) {
            _events |= EVENT_RAPID_RELOCATION;
            _transportedSinceMs = nowMs;
        }
        next = MovementState::TRANSPORTED;
    } else if (vibRatio >= _t.vibrationRatio) {
        next = MovementState::VIBRATING;
    } else if (avgMotion >= _t.movingG) {
        next = MovementState::MOVING;
    } else if (_state != MovementState::STATIONARY) {
        // Calm: require a continuous calm window before declaring stationary.
        if (_calmSinceMs == 0) _calmSinceMs = nowMs;
        if (nowMs - _calmSinceMs >= _t.clearWindowMs) {
            next = MovementState::STATIONARY;
            _transportedSinceMs = 0;
        } else {
            next = _state; // hold current state during the calm window
        }
    } else {
        _calmSinceMs = 0;
    }

    // Prolonged displacement event fires once while transported.
    if (next == MovementState::TRANSPORTED && _transportedSinceMs > 0 &&
        (nowMs - _transportedSinceMs) >= _t.prolongedDisplacementMs) {
        _events |= EVENT_PROLONGED_DISPLACEMENT;
    }

    if (next == MovementState::STATIONARY) _calmSinceMs = 0;
    _state = next;
    return _state;
}

} // namespace ap
