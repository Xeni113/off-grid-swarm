// GENERATED FILE - DO NOT HAND-EDIT.
// Source: tests/link_adaptation_parity/generate_fixtures.py,
// which runs simulation/link_adaptation.py (the source of truth)
// and records its decisions. Regenerate with:
//   python tests/link_adaptation_parity/generate_fixtures.py
#ifndef LINK_ADAPTATION_FIXTURES_H
#define LINK_ADAPTATION_FIXTURES_H

#include <cstdint>

namespace linkadapt_fixtures {

enum OpType { OP_EVAL = 0, OP_RESET = 1 };

struct FixtureOp {
    uint8_t type;
    float   rssi;
    float   snr;
    float   etx;
    int     retries;
    int     samples;
    uint32_t nowMs;
    uint8_t changed;   // expected 'operating point changed'
    uint8_t sf;        // expected SF after the op
    int8_t  power;     // expected TX power (dBm) after the op
    uint8_t mode;      // expected mode after the op
};

struct Scenario {
    const char* name;
    const FixtureOp* ops;
    int count;
};

// Scenario op arrays

const FixtureOp kOps_boost_via_degraded_etx[] = {
    { 0, -120.0f, 0.0f, 3.5f, 0, 4, 0u, 0, 9, 20, 1 },
    { 0, -120.0f, 0.0f, 3.5f, 0, 4, 1u, 0, 9, 20, 1 },
    { 0, -120.0f, 0.0f, 3.5f, 0, 4, 2u, 1, 12, 22, 2 },
};

const FixtureOp kOps_boost_via_retry_count[] = {
    { 0, -120.0f, 0.0f, 1.0f, 1, 0, 0u, 0, 9, 20, 1 },
    { 0, -120.0f, 0.0f, 1.0f, 1, 0, 1u, 0, 9, 20, 1 },
    { 0, -120.0f, 0.0f, 1.0f, 1, 0, 2u, 1, 12, 22, 2 },
};

const FixtureOp kOps_boost_via_weak_rssi[] = {
    { 0, -130.0f, 0.0f, 1.0f, 0, 0, 0u, 0, 9, 20, 1 },
    { 0, -130.0f, 0.0f, 1.0f, 0, 0, 1u, 0, 9, 20, 1 },
    { 0, -130.0f, 0.0f, 1.0f, 0, 0, 2u, 1, 12, 22, 2 },
};

const FixtureOp kOps_cold_start_unknown_stays_mid[] = {
    { 0, -120.0f, 0.0f, 1.0f, 0, 0, 0u, 0, 9, 20, 1 },
    { 0, -120.0f, 0.0f, 1.0f, 0, 0, 1u, 0, 9, 20, 1 },
    { 0, -120.0f, 0.0f, 1.0f, 0, 0, 2u, 0, 9, 20, 1 },
};

const FixtureOp kOps_first_change_exempt_from_hold[] = {
    { 0, -90.0f, 0.0f, 1.0f, 0, 0, 0u, 0, 9, 20, 1 },
    { 0, -90.0f, 0.0f, 1.0f, 0, 0, 1u, 0, 9, 20, 1 },
    { 0, -90.0f, 0.0f, 1.0f, 0, 0, 2u, 1, 7, 14, 0 },
    { 0, -130.0f, 0.0f, 1.0f, 0, 0, 3u, 0, 7, 14, 0 },
    { 0, -130.0f, 0.0f, 1.0f, 0, 0, 4u, 0, 7, 14, 0 },
    { 0, -130.0f, 0.0f, 1.0f, 0, 0, 5u, 0, 7, 14, 0 },
    { 0, -130.0f, 0.0f, 1.0f, 0, 0, 600001u, 0, 7, 14, 0 },
    { 0, -130.0f, 0.0f, 1.0f, 0, 0, 600002u, 0, 7, 14, 0 },
};

const FixtureOp kOps_flip_flop_never_changes[] = {
    { 0, -90.0f, 0.0f, 1.0f, 0, 0, 0u, 0, 9, 20, 1 },
    { 0, -130.0f, 0.0f, 1.0f, 0, 0, 600000u, 0, 9, 20, 1 },
    { 0, -90.0f, 0.0f, 1.0f, 0, 0, 1200000u, 0, 9, 20, 1 },
    { 0, -130.0f, 0.0f, 1.0f, 0, 0, 1800000u, 0, 9, 20, 1 },
    { 0, -90.0f, 0.0f, 1.0f, 0, 0, 2400000u, 0, 9, 20, 1 },
    { 0, -130.0f, 0.0f, 1.0f, 0, 0, 3000000u, 0, 9, 20, 1 },
};

const FixtureOp kOps_mid_when_no_signal[] = {
    { 0, -115.0f, 2.0f, 2.0f, 0, 10, 0u, 0, 9, 20, 1 },
    { 0, -115.0f, 2.0f, 2.0f, 0, 10, 1u, 0, 9, 20, 1 },
    { 0, -115.0f, 2.0f, 2.0f, 0, 10, 2u, 0, 9, 20, 1 },
    { 0, -115.0f, 2.0f, 2.0f, 0, 10, 3u, 0, 9, 20, 1 },
};

const FixtureOp kOps_min_hold_blocks_early_reversion[] = {
    { 0, -90.0f, 0.0f, 1.0f, 0, 0, 0u, 0, 9, 20, 1 },
    { 0, -90.0f, 0.0f, 1.0f, 0, 0, 1u, 0, 9, 20, 1 },
    { 0, -90.0f, 0.0f, 1.0f, 0, 0, 2u, 1, 7, 14, 0 },
    { 0, -130.0f, 0.0f, 1.0f, 0, 0, 3u, 0, 7, 14, 0 },
    { 0, -130.0f, 0.0f, 1.0f, 0, 0, 4u, 0, 7, 14, 0 },
    { 0, -130.0f, 0.0f, 1.0f, 0, 0, 600002u, 0, 7, 14, 0 },
    { 0, -130.0f, 0.0f, 1.0f, 0, 0, 600003u, 0, 7, 14, 0 },
    { 0, -130.0f, 0.0f, 1.0f, 0, 0, 600004u, 1, 12, 22, 2 },
};

const FixtureOp kOps_non_canonical_start_preserved[] = {
    { 1, 0.0f, 0.0f, 0.0f, 0, 0, 0u, 0, 10, 14, 1 },
    { 0, -115.0f, 2.0f, 2.0f, 0, 0, 0u, 0, 10, 14, 1 },
    { 0, -115.0f, 2.0f, 2.0f, 0, 0, 1u, 0, 10, 14, 1 },
    { 0, -90.0f, 0.0f, 1.0f, 0, 0, 2u, 0, 10, 14, 1 },
    { 0, -90.0f, 0.0f, 1.0f, 0, 0, 3u, 0, 10, 14, 1 },
    { 0, -90.0f, 0.0f, 1.0f, 0, 0, 4u, 1, 7, 14, 0 },
};

const FixtureOp kOps_reset_restores_operating_point[] = {
    { 0, -130.0f, 0.0f, 1.0f, 0, 0, 0u, 0, 9, 20, 1 },
    { 0, -130.0f, 0.0f, 1.0f, 0, 0, 1u, 0, 9, 20, 1 },
    { 0, -130.0f, 0.0f, 1.0f, 0, 0, 2u, 1, 12, 22, 2 },
    { 1, 0.0f, 0.0f, 0.0f, 0, 0, 0u, 0, 7, 14, 0 },
    { 0, -120.0f, 0.0f, 1.0f, 0, 0, 3u, 0, 7, 14, 0 },
    { 0, -120.0f, 0.0f, 1.0f, 0, 0, 4u, 0, 7, 14, 0 },
};

const FixtureOp kOps_save_via_etx_samples[] = {
    { 0, -120.0f, 0.0f, 1.1f, 0, 1, 0u, 0, 9, 20, 1 },
    { 0, -120.0f, 0.0f, 1.1f, 0, 2, 1u, 0, 9, 20, 1 },
    { 0, -120.0f, 0.0f, 1.1f, 0, 3, 2u, 0, 9, 20, 1 },
    { 0, -120.0f, 0.0f, 1.1f, 0, 4, 3u, 0, 9, 20, 1 },
    { 0, -120.0f, 0.0f, 1.1f, 0, 4, 4u, 0, 9, 20, 1 },
    { 0, -120.0f, 0.0f, 1.1f, 0, 4, 5u, 1, 7, 14, 0 },
};

const FixtureOp kOps_save_via_strong_rssi_after_consecutive[] = {
    { 0, -90.0f, 0.0f, 1.0f, 0, 0, 0u, 0, 9, 20, 1 },
    { 0, -90.0f, 0.0f, 1.0f, 0, 0, 1u, 0, 9, 20, 1 },
    { 0, -90.0f, 0.0f, 1.0f, 0, 0, 2u, 1, 7, 14, 0 },
};

const FixtureOp kOps_save_via_strong_snr[] = {
    { 0, -110.0f, 9.0f, 1.0f, 0, 0, 0u, 0, 9, 20, 1 },
    { 0, -110.0f, 9.0f, 1.0f, 0, 0, 1u, 0, 9, 20, 1 },
    { 0, -110.0f, 9.0f, 1.0f, 0, 0, 2u, 1, 7, 14, 0 },
};

const Scenario kScenarios[] = {
    { "boost_via_degraded_etx", kOps_boost_via_degraded_etx, 3 },
    { "boost_via_retry_count", kOps_boost_via_retry_count, 3 },
    { "boost_via_weak_rssi", kOps_boost_via_weak_rssi, 3 },
    { "cold_start_unknown_stays_mid", kOps_cold_start_unknown_stays_mid, 3 },
    { "first_change_exempt_from_hold", kOps_first_change_exempt_from_hold, 8 },
    { "flip_flop_never_changes", kOps_flip_flop_never_changes, 6 },
    { "mid_when_no_signal", kOps_mid_when_no_signal, 4 },
    { "min_hold_blocks_early_reversion", kOps_min_hold_blocks_early_reversion, 8 },
    { "non_canonical_start_preserved", kOps_non_canonical_start_preserved, 6 },
    { "reset_restores_operating_point", kOps_reset_restores_operating_point, 6 },
    { "save_via_etx_samples", kOps_save_via_etx_samples, 6 },
    { "save_via_strong_rssi_after_consecutive", kOps_save_via_strong_rssi_after_consecutive, 3 },
    { "save_via_strong_snr", kOps_save_via_strong_snr, 3 },
};

const int kScenarioCount = 13;

} // namespace linkadapt_fixtures

#endif // LINK_ADAPTATION_FIXTURES_H