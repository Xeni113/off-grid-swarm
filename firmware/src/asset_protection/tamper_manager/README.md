# Tamper Manager

Detects enclosure opening, mounting removal, and physical movement, and latches them into a persisted alert mask that raises the mesh alarm cadence.

## Inputs
- `feedEnclosureSwitch(lidClosed, nowMs)` — reed/microswitch on the lid (LOW = closed), 2 s debounce. Only sampled when the switch is fitted (`ENC=1` provisioning) to avoid false alarms from a floating pin.
- `feedMotion(motionG, tiltDeg, nowMs)` — one IMU sample; runs the `movement_analyzer` internally and latches:
  - `TAMPER_MOVED` on `RAPID_RELOCATION` (transport signature)
  - `TAMPER_PROLONGED` on prolonged displacement (≥15 min)
  - `TAMPER_MOUNT_REMOVED` via the tilt heuristic: sustained deviation from `mountTiltDeg` beyond `mountTiltToleranceDeg` for `mountWindowMs` (defaults: 0°, 25°, 10 s).

## Output
- `flags()` bitmask (0x01..0x08) persisted via `ConfigManager::get/setAssetFlags` (NVS) — survives reboot.
- `isAlarmed()` → telemetry_manager raises the 30 s alarm cadence and sets `FAULT_TAMPER` + `tamper` fields.
- Cleared only by an explicit `REARM` (serial or mesh command) — never by a single calm sample.

## Notes
- Without a fitted switch, enclosure detection is inert by design (no false alarms).
- Mount-removal doubles as capsize/flood detection (a tilted-over buoy is `MOUNT_REMOVED` until re-armed after recovery).
- Thresholds: see `movement_analyzer/README.md`; mount tolerances are runtime-configurable via `setMountConfig`.
