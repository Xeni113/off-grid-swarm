# TELEMETRY_TRACEABILITY_MATRIX — Phase 3

**Date:** 2026-08-17 · **Author:** Principal Systems Engineer
**Purpose:** every field that crosses the wire is traced to its **source**, its **packet structure**, and its **destination**. No undocumented telemetry field is allowed; any field not in this matrix is not serialized.
**Chain verified:** `Sensor → TelemetryManager → PacketManager → Routing Layer → Radio Layer → Gateway` (see `docs/TELEMETRY_PIPELINE_AUDIT.md` for the stage-by-stage audit; gaps G16/G17 are now closed).

---

## 1. Field traceability (TelemetryData → JSON "mesh" frame)

| # | Field (struct) | JSON key | Source (module → function) | Producer class | Destination / consumer |
|---|---|---|---|---|---|
| 1 | `nodeId` | `node` | `ConfigManager::getConfig().nodeId` (serial provisioning) | config_manager | Gateway identity; routing dedup key (`LoRaManager::isDuplicate`) |
| 2 | `waterLevelMm` | `water` | `SensorManager::getWaterLevelMm` (JSN-SR04T trig/echo, 30 ms timeout) | sensor_manager | Gateway; alarm eval (`waterAlarmThresholdMm`); last-seen DB |
| 3 | `batteryPercentage` | `battery` | `PowerManager::getBatteryPercentage` (LiFePO4 curve, ADC divider 1:1) | power_manager | Gateway; energy policy (CONSERVE/CRITICAL classification) |
| 4 | `temperature` | `temp` | `SensorManager::getTemperature` (MPU6050 temperature channel) | sensor_manager | Gateway (cabin/board temp) |
| 5 | `tiltAngleDeg` | `tilt` | `SensorManager::getTiltAngleDeg` (accel → acos vertical) | sensor_manager | Gateway; alarm eval (≥ 30°); movement analyzer |
| 6 | `timestamp` | `timestamp` | `TelemetryManager` `millis()/1000` (uptime seconds) | telemetry_manager | Gateway; dedup seq correlation |
| 7 | `faultFlags` | `fault` | OR of: `SensorManager` (SENSOR/IMU/PROBE/BARO), radio init/TX (RADIO), energy (LOW_BATTERY), `TamperManager` (TAMPER), `GeofenceManager` (GEOFENCE) | multi | Gateway health; distinguishes "no flood" from "dead sensor" |
| 8 | `solarMv` | `solar` | `PowerManager::getSolarVoltage` (solar ADC, divider 2:1) | power_manager | Gateway; charging inference |
| 9 | `charging` | `charge` | `PowerManager::isCharging` (solar > battery + diode drop) | power_manager | Gateway |
| 10 | `tamperFlags` | `tamper` | `TamperManager::flags` (enclosure/mount/movement latches) — AP-enabled only | tamper_manager | Gateway; recovery DB |
| 11 | `geoZone` | `zone` | `GeofenceManager::zone` (0 inside / 1 breach / 2 unknown) — AP-enabled only | geofence_manager | Gateway; theft alert |
| 12 | `stageMm` | `stage` | `SensorManager::getStageMm` — **MS5837 probe** (G16): `(P_abs − P_atm)/(ρ·g)` + install datum; 0 + `FAULT_PROBE` when not measured | sensor_manager (+ bme280 for P_atm) | Gateway — **primary stage for the buoy** |
| 13 | `baroPa` | `baro` | `SensorManager::getBaroPa` — **BME280** (G17) int64 pressure; 0 + `FAULT_BARO` when absent | sensor_manager | Gateway; stage math P_atm; baro reference |
| 14 | `humidityPct` | `rh` | `SensorManager::getHumidityPct` — **BME280** (G17) int32 humidity; 0 when absent | sensor_manager | Gateway; cabin RH ingress alarm (trend > 85 %) |

## 2. Mesh/command frame structure

**Mesh packet (`PacketManager::serializeMesh`)** — every telemetry row above plus routing headers:

| Key | Source | Meaning |
|---|---|---|
| `seq` | `PacketManager` (per-node monotonic sequence) | Dedup key (`LoRaManager` 32-slot seen cache) |
| `hops` | `LoRaManager::processMeshRouting` (incremented per forward; budget `MESH_MAX_HOPS = 5`) | Loop prevention |

**Command packet (`PacketManager::serializeCommand`)** — asset-protection control, consumed locally, never routed:

| Key | Source | Meaning |
|---|---|---|
| `cmd` | `TelemetryManager::handleCommand` (serial / RX) | `RECOVER` / `REARM` / `BEACON ON|OFF` vocabulary |
| `node` | caller | Target node id (`*` = all) |
| `nonce` | caller | Anti-replay aid |

## 3. Data-flow / destination

```
[Source fields 1-14, assembled by TelemetryManager::collectAndSend]
        │
        ▼
PacketManager::serializeMesh  →  JSON {"node","seq","hops","water","battery",
                                       "temp","tilt","timestamp","fault","solar",
                                       "charge","tamper","zone","stage","baro","rh"}
        │
        ▼
LoRaManager::transmitRaw  →  SX1262 RF  →  neighbor(s): processMeshRouting
        │                                       (dedup → hop++ → re-TX)
        ▼
Gateway role (same firmware): handleIncomingPackets → "[Mesh RX Payload]" serial JSON
        └─ the sole documented egress today (no IP/storage bridge — see pipeline audit F9)
```

## 4. Manager-internal values (NOT wire fields — documented so nothing is "hidden")

| Getter | Producer | Purpose | Wire? |
|---|---|---|---|
| `SensorManager::getAirTempC` | BME280 air temperature | Cabin temp for future ρ(T) density correction and RH-trend interpretation | **No** — consumed in-firmware only |
| `SensorManager::getProbeTempC` | MS5837 probe temperature | Density/plausibility (currently ρ = 1000 constant — documented simplification) | **No** |
| `SensorManager::getMotionMagnitudeG` | MPU6050 | Movement analyzer input (asset protection) | **No** (feeds `tamperFlags`) |
| `PowerManager` energy level | voltage classification | Cadence selection, `FAULT_LOW_BATTERY` | **No** (visible via `fault` + cadence) |

## 5. Gaps / caveats

1. **`temperature` source ambiguity** — the wire `temp` is the **IMU** channel (board temp), not the BME280 air temp; `getAirTempC` is not serialized. Intentional (payload size; RH is the ingress signal), but a gateway cannot distinguish board vs air temp from the frame. Flagged for the field-trial payload review.
2. **`geoZone`/`tamperFlags` are AP-only** — zero when `_apEnabled == false`; a gateway cannot tell "AP disabled" from "secure". Documented default.
3. **Stage vs water alarm source** — `stageMm` is telemetry-integrated but the alarm eval still keys on `waterLevelMm` (ultrasonic); switching the primary alarm to stage with the install datum is the documented follow-on (SENSOR_IMPLEMENTATION_REPORT §6.5).
4. **Gateway egress is serial JSON** — the "destination" of every field is currently the serial console/logger; an IP/storage bridge is the P2 gap from the pipeline audit.

**Verdict:** every wire field now has a single traceable source, a defined packet slot, and a defined destination; the new G16/G17 fields (`stage`, `baro`, `rh`) are covered end-to-end and bounded by plausibility validation.
