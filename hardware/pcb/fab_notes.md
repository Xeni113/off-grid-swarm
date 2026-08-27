# V1 carrier PCB — fabrication notes (design inputs)

**Status: [DESIGN INPUTS]** — text that belongs on the fab drawing / order once the design exists. Values marked **fab-confirm** are locked with the fabricator during design, not invented here.

## 1. Order summary

- **Part:** "Off-Grid Swarm V1 buoy carrier" · 2-layer · ~60×40 mm · ENIG · 1 oz Cu (fab-confirm)
- **Qty (prototype):** 5 boards + stencil (per `BOM_FINAL.md` row 2; JLCPCB/PCBWay)
- **Finish:** ENIG; solder mask green; silkscreen both sides
- **RoHS:** yes (all parts RoHS — lead-free assembly)

## 2. DFM requirements

| Item | Note |
|---|---|
| Panelization | V-score or tab-route (fab-confirm); keepout for RF edge |
| Stencil | 0.1 mm laser-cut, aligned to the IC footprints (ESP32-S3 module + E22-900M30S + TPS61023 + CN3152) |
| Edge plating | none (antenna edge must stay clear) |
| Fiducials | 2× fiducials for the stencil step (fab-confirm) |
| Silkscreen | reference designators + board name + rev; polarity marks on all polarized parts (SS34, TVS, CN3152, USB-C, battery harness) |
| Test points | exposed, ≥ 1 mm pad (TP_3V3, TP_VBAT, TP_VEXT, TP_BAT_ADC, TP_SOL_ADC, radio RST/BUSY/DIO1) |
| Mounting | 4× M3 holes per `11_mechanical_enclosure.md`; mounting hardware not plated (isolation) |

## 3. Assembly-order notes (for the fab/assembly)

Soldering order per `docs/hardware/ASSEMBLY_GUIDE.md` (passives → ICs with stencil → modules → headers). The E22-900M30S is a castellated SMD module; the ESP32-S3-WROOM-1-N8 is a reflow module with an antenna keepout on the module itself — no copper under the module's antenna area.

## 4. Files the fab needs (produced by the design step, not present here)

Gerbers (RS-274X) · NC drill · BOM with positions · centroid/placement file · fab drawing (this text) · stencil Gerber · netlist (for continuity test / fixture).

## 5. Receiving inspection (after fab)

Per `docs/hardware/ASSEMBLY_GUIDE.md` and `V1_PCB_REQUIREMENTS.md` §10: visual + AOI (solder, alignment), continuity on VBAT/3V3/GND, no shorts between 3V3_ALWAYS and VEXT with the gate off, I2C addresses 0x68/0x76/0x77 present on the G5 scan.
