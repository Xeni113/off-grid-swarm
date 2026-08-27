# V1 PCB Preparation Package

**Date:** 2026-08-19
**Hardware Freeze:** V1.0 — FINAL
**Purpose:** PCB layout constraints and requirements for V1 prototype

---

## 1. Placement Constraints

### 1.1 Component Placement Rules

| Component | Placement Rule | Reason |
|---|---|---|
| ESP32-WROOM-32 | Center of board | All GPIO accessible |
| E22-400T22S | Near GPIO 13/14 edge | Short UART traces to radio |
| BMP280 | Near I2C bus, away from power | Signal integrity |
| MPU6050 | Near center, flat orientation | Tilt detection accuracy |
| JSN-SR04T connector | Board edge | Cable routing |
| Neo-6M connector | Board edge, antenna clearance | Sky view for GPS |
| Battery connector | Near AMS1117 input | Short power path |
| Solar connector | Near CN3065 input | Short charging path |
| Voltage dividers | Near ADC pins (GPIO 36/39) | Short analog traces |
| Decoupling caps | Adjacent to IC power pins | High-frequency filtering |

### 1.2 Keep-Out Zones

| Area | Size | Reason |
|---|---|---|
| Under E22 antenna | 10mm radius | RF isolation |
| Under GPS antenna | 10mm radius | RF isolation |
| Near AMS1117 | 5mm radius | Thermal dissipation |
| Board edges | 2mm clearance | Manufacturing tolerance |

---

## 2. Routing Constraints

### 2.1 Trace Width Requirements

| Net Type | Minimum Width | Recommended | Current |
|---|---|---|---|
| Power (V3V3, VEXT) | 20 mil | 30 mil | Up to 200mA |
| Power (VBAT) | 20 mil | 30 mil | Up to 1A |
| Digital signals | 8 mil | 10 mil | <10mA |
| I2C (SDA, SCL) | 8 mil | 10 mil | <1mA |
| UART (TX, RX) | 8 mil | 10 mil | <1mA |
| ADC (VBAT, VSOLAR) | 8 mil | 10 mil | <1mA |

### 2.2 Trace Length Requirements

| Net Type | Maximum Length | Notes |
|---|---|---|
| I2C (SDA, SCL) | 10cm total | Capacitive loading at 100kHz |
| UART (E22) | 15cm | 9600 baud (forgiving) |
| UART (GPS) | 20cm | 9600 baud (forgiving) |
| ADC traces | 5cm | Minimize noise coupling |
| Power traces | As short as possible | Minimize voltage drop |

### 2.3 Routing Rules

| Rule | Requirement |
|---|---|
| No 90° turns | Use 45° or curved traces |
| No stubs | Route point-to-point |
| I2C bus | Keep SDA/SCL parallel, matched length |
| UART bus | Keep TX/RX pairs close |
| Power traces | Route away from sensitive analog |
| Ground plane | Continuous under all components |

---

## 3. Grounding Requirements

### 3.1 Ground Strategy

| Requirement | Implementation |
|---|---|
| Single-point ground | Battery negative terminal |
| Star ground topology | Power and signal grounds meet at battery |
| Ground plane | Continuous pour on both layers (2-layer PCB) |
| No ground cuts | Under I2C, UART, or ADC traces |
| Analog ground | Separate from power ground (connect at single point) |

### 3.2 Ground Connection Order

1. Battery negative → Protection board (DW01A/FS8205A)
2. Protection board GND → AMS1117 GND
3. AMS1117 GND → ESP32 GND
4. ESP32 GND → All sensor GND
5. ESP32 GND → E22 GND

---

## 4. RF Considerations

### 4.1 E22-400T22S (433 MHz)

| Consideration | Requirement |
|---|---|
| Antenna placement | Board edge, 5mm clearance from components |
| Keep-out zone | No copper, no components under antenna |
| SMA connector | Edge-mounted, 50Ω feed |
| Trace matching | Module has integrated PA — no matching needed |
| Ground pour | Under module, no cuts |

### 4.2 Neo-6M GPS

| Consideration | Requirement |
|---|---|
| Antenna | External patch antenna — must have sky view |
| UART traces | <20cm, away from digital noise |
| VEXT switching | Neo-6M on switched rail (power saving) |
| Ground pour | Under module for shielding |

---

## 5. Power Integrity Considerations

### 5.1 Decoupling Requirements

| Component | Capacitor | Placement | Purpose |
|---|---|---|---|
| ESP32 3V3 | On DevKit | — | Onboard decoupling |
| E22 VCC | 100nF ceramic | Adjacent to VCC pin | High-frequency filtering |
| BMP280 VCC | 100nF ceramic | Adjacent to VCC pin | High-frequency filtering |
| AMS1117 input | 10µF ceramic | Adjacent to VIN pin | Input stability |
| AMS1117 output | 22µF ceramic | Adjacent to VOUT pin | Output stability |
| V3V3 rail | 100µF electrolytic | Near ESP32 | Bulk capacitance for TX spikes |

### 5.2 High Current Paths

| Path | Current | Trace Width | Notes |
|---|---|---|---|
| Battery → AMS1117 | Up to 200mA | 30 mil | Main power path |
| AMS1117 → ESP32 | Up to 50mA | 20 mil | Always-on |
| AMS1117 → E22 | Up to 120mA | 30 mil | TX spikes |
| GPIO 25 → VEXT | Up to 50mA | 20 mil | Switched power |

### 5.3 EMI Risks

| Source | Risk | Mitigation |
|---|---|---|
| E22 TX (120mA) | V3V3 rail disturbance | 100µF bulk cap |
| ESP32 WiFi (not used) | N/A | WiFi disabled in firmware |
| GPS acquisition (50mA) | VEXT rail disturbance | Decoupling near GPS |
| I2C clock (100kHz) | Crosstalk to ADC | Route away from ADC traces |

---

## 6. PCB Layer Recommendations

### 6.1 Layer Stack (2-Layer)

| Layer | Content | Notes |
|---|---|---|
| Top | Components, signal traces, power traces | Primary routing |
| Bottom | Ground pour, signal traces | Ground plane |

### 6.2 Layer Stack (4-Layer, if needed)

| Layer | Content | Notes |
|---|---|---|
| Top | Components, signal traces | Primary routing |
| Inner 1 | Ground plane | Continuous pour |
| Inner 2 | Power plane | V3V3, VEXT, VBAT |
| Bottom | Signal traces, test points | Secondary routing |

**Recommendation:** 2-layer is sufficient for this design. 4-layer only if RF performance issues arise.

---

## 7. PCB Review Checklist

### 7.1 Before Layout

| Item | Check | Status |
|---|---|---|
| Schematic netlist complete | All nets defined | □ |
| Footprint library loaded | All components have footprints | □ |
| Board outline defined | Dimensions set | □ |
| Layer stackup defined | 2 or 4 layer | □ |
| Design rules set | Trace width, clearance | □ |

### 7.2 During Layout

| Item | Check | Status |
|---|---|---|
| Component placement logical | Per §1.1 rules | □ |
| Keep-out zones respected | Per §1.2 rules | □ |
| Trace widths correct | Per §2.1 rules | □ |
| Trace lengths acceptable | Per §2.2 rules | □ |
| Ground plane continuous | No cuts under signals | □ |
| Decoupling caps placed | Adjacent to ICs | □ |
| Power traces wide enough | Per §2.1 rules | □ |

### 7.3 After Layout

| Item | Check | Status |
|---|---|---|
| DRC clean | No violations | □ |
| All nets connected | No unrouted | □ |
| Netlist matches schematic | No missing connections | □ |
| BOM matches layout | All components placed | □ |
| Gerber files generated | All layers exported | □ |
| Drill files generated | All holes defined | □ |
| Pick-and-place file | Component positions | □ |

---

**END OF PCB PREPARATION PACKAGE**
