# Geofence Manager

Emergency position check: deployment coordinate + allowed radius → `INSIDE` / `BREACH` / `UNKNOWN`.

## Behavior
- `feedPosition(loc)` each wake (rate-limited to 1/min by the caller).
- **Breach latches immediately** when distance > `radiusM`.
- **Clear requires hysteresis:** 3 consecutive samples inside `radiusM − hysteresisMarginM` (defaults: 500 m radius, 50 m margin, 3 samples). Oscillation in the margin band never clears a breach.
- **UNKNOWN position** (no GPS fitted / no fix) never produces a false breach, and a latched breach persists across UNKNOWN (a reboot during GPS cold-start cannot silently clear a theft alert).
- `restoreBreach()` re-arms a latched breach from NVS on boot.

## Integration
- Provisioning: `POS=lat,lon` (both fields), `RAD=<m>`, `AP=0|1`.
- Telemetry: `zone` field (0 inside / 1 breach / 2 unknown) + `FAULT_GEOFENCE` (0x20) while breached; breach raises the 30 s alarm cadence.
- Clear: `REARM` (serial or mesh) only.

## Honest limitation
Without GPS hardware, the geofence is always `UNKNOWN` — it contributes no false positives, but breach detection for drift/theft then relies on the IMU analyzer and neighbor/RSSI history. GPS remains a V1.1 add-on (see `ASSET_PROTECTION_THREAT_MODEL.md` §4).
