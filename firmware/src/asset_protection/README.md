# Asset Protection Subsystem

Prevents and mitigates node loss (theft, drift, anchor failure, flooding, tampering, retrieval failure) for the Off-Grid Swarm mesh. Non-military, humanitarian infrastructure: reliability > sophistication, low power, low BOM.

**Threat model & rationale:** `docs/ASSET_PROTECTION_THREAT_MODEL.md`
**Field validation:** `docs/ASSET_PROTECTION_TEST_PLAN.md`

## Modules

| Module | Purpose | Hardware |
|---|---|---|
| `movement_analyzer/` | IMU motion classification (stationary/vibrating/moving/transported) + relocation events | MPU6050 (existing) |
| `tamper_manager/` | Enclosure-open, mount-removal, movement tamper latches | reed switch (optional GPIO16) |
| `geofence_manager/` | Deployment coordinates + radius breach detection | GPS (optional UART1) |
| `node_recovery_database/` | Neighbor/RSSI history, GPS snapshots, last-contact, NVS persistence | none |
| `recovery_manager/` | LED/buzzer beacon modes, remote activation, auto-timeout | LED GPIO18, buzzer GPIO21 |
| `battery_recovery_manager/` | Final telemetry, emergency save, hibernation cadence | none |
| `gps_interface.*` | NMEA UART reader (optional) | GPS (optional) |
| `nmea_parser.*`, `geo_types.h` | GPS parsing + haversine geometry | none |

**Pins** (proposed V1.1, optional): `HAL::ENCLOSURE_SWITCH` 16, `RECOVERY_LED` 18, `RECOVERY_BUZZER` 21, `GPS_UART_RX/TX` 47/48. The node runs correctly with none fitted.

**Integration:** `telemetry_manager.cpp` feeds per-loop inputs (enclosure, motion, beacon tick), checks the geofence once per minute, records neighbors from every valid RX, handles `RECOVER`/`REARM` commands, and triggers the final telemetry + emergency save at CRITICAL energy. Tamper/geofence state travels in the telemetry `fault`, `tamper`, and `zone` fields.

**Power policy:** beacon LED allowed at CONSERVE+; buzzer only at HEALTHY; all activations time-bounded (15 min). Geofence/tamper checks and NVS persists are rate-limited (1/min).

**Tests:** `firmware/test/test_native.cpp` — geo, NMEA, movement, tamper, geofence, recovery DB, beacon, battery-recovery, command codec, config keys (20-test suite, all PASS).
