# V1 carrier PCB — design acceptance checklist

**Status: [DESIGN INPUTS]** — this checklist gates the design when it is created (executed by the PCB engineer + reviewer). From `docs/V1_PCB_REQUIREMENTS.md` §10.

| # | Gate | Check | Pass |
|---|---|---|---|
| 1 | Pin audit | Schematic netlist matches `connectivity_netlist.csv` **and** `hal_interface.h` 13 base pins 1:1 (automated diff); V1.1 pins routed to J7 | ☐ |
| 2 | Power review | Rail topology matches `04_power_architecture.md`: VBAT → PTC → TPS61023 → 3V3_ALWAYS; VEXT switched by DMG2305/2N7002; divider ratios exactly 1:1 / 2:1 (FSR 6.2 V / 9.3 V) | ☐ |
| 3 | I2C review | Addresses 0x68 (MPU6050) · 0x76 (MS5837) · 0x77 (BME280, SDO→3V3) with correct strapping; 2.2 kΩ pull-ups to 3V3_ALWAYS; 100 Ω series; 100 kHz for the 10 m probe | ☐ |
| 4 | RF review | 50 Ω trace / pigtail per `stackup_and_constraints.md`; antenna keepout; TVS2 on the antenna line; RF group separated | ☐ |
| 5 | Manufacturability | ERC clean; DRC clean; Gerbers + drill + BOM positions + fab drawing exist; stencil matches; netlist for continuity test | ☐ |
| 6 | Bench bring-up | First assembled carrier passes `docs/V1_BENCH_PROTOTYPE_PLAN.md` (boot, rails, I2C scan, radio loopback, ADC cal, sleep ≤ 30 µA target) | ☐ |

**Gate rule:** the design is not frozen and `BOM_FINAL.md` row 2 is not orderable until gates 1–5 pass in review **and** gate 6 passes on the first assembled board (field quantity after).
