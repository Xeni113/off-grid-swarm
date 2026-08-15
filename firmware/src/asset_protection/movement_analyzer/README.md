# Movement Analyzer — Thresholds

Detects theft / anchor-failure / drift signatures from the IMU. One motion sample per feed: `motion_g = |accel| / 9.81 − 1` (0 = static).

## States

| State | Meaning | Evidence |
|---|---|---|
| `STATIONARY` | anchored and calm | all samples below `movingG` for `clearWindowMs` |
| `VIBRATING` | short bursts of motion | ≥ `vibrationRatio` of samples in `vibrationWindowMs` exceed `vibrationG` |
| `MOVING` | sustained moderate motion (waves, towing) | mean \|motion\| in window ≥ `movingG`, below vibration signature |
| `TRANSPORTED` | land-vehicle / rough-tow signature | ≥ `transportRatio` of samples in `transportWindowMs` exceed `vibrationG` |

## Default thresholds (tunable at runtime)

| Parameter | Default | Rationale |
|---|---|---|
| `vibrationG` | 0.15 g | above normal buoy wave heave (±0.05–0.1 g) |
| `movingG` | 0.05 g | low bar for "not static" |
| `vibrationWindowMs` | 5 000 | short window catches tapping/tampering |
| `vibrationRatio` | 0.50 | half the window must be moving |
| `transportWindowMs` | 60 000 | vehicle jostling is sustained |
| `transportRatio` | 0.60 | 60% of a minute of strong motion |
| `clearWindowMs` | 10 000 | calm required before declaring stationary |
| `prolongedDisplacementMs` | 900 000 (15 min) | transported ≥ 15 min → `PROLONGED_DISPLACEMENT` |

## Events

- `RAPID_RELOCATION` — fires once on entry to `TRANSPORTED` (vehicle signature; the strongest theft cue).
- `PROLONGED_DISPLACEMENT` — fires once when transported for ≥ 15 min (anchor failure drifting with debris or long-haul theft).

## Feed cadence

The analyzer is fed at the active-loop rate (≥ 1 sample / 500 ms during wake windows). Deep-sleep gaps appear as time gaps; windowed ratios ignore out-of-window samples. For theft-grade sensitivity the wake window must include a dense sampling burst (see `tamper_manager` integration in `telemetry_manager.cpp`).

## Validation

- Unit tests: `firmware/test/test_native.cpp` (`test_movement_analyzer_states`, `test_movement_analyzer_events`).
- Field tuning: `docs/ASSET_PROTECTION_TEST_PLAN.md` §4 (theft simulation) calibrates `transportRatio` against a real vehicle ride.
