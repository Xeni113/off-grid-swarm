# Node Recovery Database

Last-seen tracking for search-and-recovery: who heard this node last, at what signal, with the last GPS fix and contact times.

## Tables (bounded, no heap)
| Table | Size | Content |
|---|---|---|
| Neighbors | 16 | `(origin, rssi, snr, lastSeenMs, count)` — updated on every valid RX; oldest evicted when full |
| GPS snapshots | ring of 8 | `(location, fix quality, time)` — recorded when a fix arrives |
| Last contact | 1 | last TX, last RX, last GPS fix, neighbor count |

## Persistence (NVS `asset_recov`, rate-limited)
- `persist()` writes the compact neighbor string + latest GPS fix + contact times.
- `loadPersisted()` restores after reboot — the recovery datum survives node death.
- Caller (`telemetry_manager.persistAssetState`) rate-limits to 1/min per POWER_MANAGEMENT.md (persistent writes are rate-limited).

## Consumption
- `telemetry_manager` records a neighbor on every valid inbound frame (including duplicates — a repeat sender is a live sender).
- `sendEmergencySave` and the CRITICAL final packet snapshot the latest GPS fix into the battery-recovery save state.
- Field crews use `STATUS`-dumped neighbor records + the emergency save as the retrieval baseline (`ASSET_PROTECTION_TEST_PLAN.md` T14/T17).

## Notes
- GPS snapshots only exist when GPS hardware is fitted; the DB is fully functional without it (neighbors + contacts only).
- `persist()` is safe to call at any cadence; `_persistDirty` skips redundant writes.
