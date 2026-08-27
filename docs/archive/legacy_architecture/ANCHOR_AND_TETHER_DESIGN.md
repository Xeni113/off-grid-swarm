# Anchor and Tether Design — V1 Buoy

**Date:** 2026-08-15
**Purpose:** Keep the buoy attached to the riverbed through a full Assam flood season with a single-failure-tolerant mooring. Drift is the #1 node-loss threat (`ASSET_PROTECTION_THREAT_MODEL.md` rank 1).

---

## 1. Mooring concept (single-failure tolerant)

```
    [Buoy] ──(primary tether, 6 mm PP rope)── [Primary anchor: concrete drag plate 25 kg]
       │
       └──(backup tether, 4 mm chain, 3 m slack)── [Backup anchor: steel grapple / tree-screw]
```

- **Primary anchor:** concrete drag plate, ~25 kg, on soft riverbed. High drag surface, no bury required. Settles into silt over days, increasing holding power.
- **Primary tether:** 6 mm polypropylene rope (floats — avoids chafe on the riverbed; low stretch) with a swivel at the buoy end to stop twist from current vortices.
- **Backup tether:** 4 mm galvanized chain, 3 m LONGER than the primary tether. The chain hangs slack so it never takes load in normal operation; if the primary rope parts or the plate drags, the chain catches on the backup anchor.
- **Backup anchor:** 8 kg steel grapple (or 0.5 m screw anchor in firm beds) — deployed upstream of the primary.

## 2. Sizing math

- Design current: 2.5 m/s flood flow.
- Drag on the buoy: F ≈ ½·ρ·Cd·A·v². With A ≈ 0.15 m² (float + box), Cd ≈ 0.8, ρ = 1000: F ≈ ½·1000·0.8·0.15·6.25 ≈ **375 N**.
- **Primary holding:** 25 kg drag plate in silt ≈ 250–400 N effective — marginal at peak, which is exactly why the backup exists (the pair shares ~2× the load).
- **Tether strength:** 6 mm PP ≈ 2,000 N breaking strength (SF > 5). 4 mm chain ≈ 5,000 N.
- **Scope:** 3:1 rope-to-depth (e.g., 3 m rope per 1 m depth) to keep the tether angle gentle and absorb current shocks; the backup chain provides the extra slack.

## 3. Failure modes and detection

| Failure | Mechanism | Detection | Action |
|---|---|---|---|
| Primary rope parts | chafe / UV / debris cut | Buoy swings free on the chain (motion signature + tilt) | `TAMPER_MOVED` alert; backup holds position |
| Primary anchor drags | flood current > holding | buoy drifts slowly (sustained motion, geofence) | drift alert; backup chain tension may re-seat it |
| Both fail | catastrophic current | free drift (transport signature, geofence breach) | last-seen DB + beacon + recovery crew |
| Chafe at the buoy eye | rope rubs the cleat | none until failure | **swivel + sacrificial sleeve at the eye, inspected at retrieval** |
| Tether fouled by debris | logs wrap the line | buoy pulled under transiently (tilt >30°) | tilt alarm; self-recovery when debris passes |

## 4. Deployment procedure (two-person, one boat)

1. **Survey:** probe the bed (soft silt vs firm) at the target coordinate; record depth and bed type in the field log.
2. **Primary:** lower the 25 kg drag plate with the primary rope coiled so it pays out freely; let the boat drift downstream to lay the rope straight, no kinks.
3. **Backup:** attach the chain to the grapple; lower it ~10–15 m upstream (relative to expected flood flow); pay out the 3 m extra slack.
4. **Buoy:** clip the swivel, release over the side; verify upright float and antenna clear.
5. **Commission:** set `POS=lat,lon`, `RAD=<m>`, `REARM`, verify `STATUS` shows geofence ARMED and alarm latch clear.
6. **Log:** coordinates (GPS handset), depth, bed type, tether lengths, slack, photos — this is the retrieval baseline and the field-log template.

## 5. Retrieval

- Approach from downstream; recover the backup chain first (it holds the buoy if the primary failed), then the primary rope.
- Never pull the buoy toward the boat by the antenna/mast.
- Inspect: rope chafe at the eye, swivel freedom, chain corrosion, grapple set — record wear for the next deployment.

## 6. BOM impact (per node)

| Item | Cost (est.) |
|---|---|
| 25 kg concrete drag plate (cast locally) | ~$4–6 |
| 8 kg steel grapple + swivel | ~$5–7 |
| 6 mm PP rope (depth×3 + 5 m) | ~$2–4 |
| 4 mm chain + shackles | ~$3–5 |
| **Total mooring** | **~$15–22/node** |

Local casting of the anchor is cheaper and field-practical; the BOM note in `docs/hardware/02_bill_of_materials.md` should be updated when procurement happens.
