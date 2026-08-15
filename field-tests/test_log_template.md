# Swarm Node Field Test Log Template

Copy this file to record individual node field deployment tests.

---

## 1. Metadata & Environment

- **Test ID**: `FT-YYYYMMDD-XX`
- **Date / Time**: `YYYY-MM-DD HH:MM`
- **Location Coordinates**: `Lat, Lon (e.g. 45.1234, -122.5678)`
- **Terrain Type**: `[ ] Clear Line of Sight | [ ] Heavy Forest | [ ] River Canyon | [ ] Urban`
- **Weather Conditions**: `[ ] Sunny | [ ] Overcast | [ ] Heavy Rain | [ ] Fog`
- **Test Operator(s)**: `Name(s)`

---

## 2. Hardware Settings Under Test

- **Transmit Node ID**: `BBXX`
- **Receive/Gateway Node ID**: `BBXX`
- **Antenna Type**: `[ ] 3dBi Rubber Duck | [ ] 6dBi Yagi | [ ] Wire Monopole`
- **LoRa Bandwidth**: `[ ] 125 kHz | [ ] 250 kHz | [ ] 500 kHz`
- **Spreading Factor**: `[ ] SF7 | [ ] SF9 | [ ] SF12`
- **TX Power Level**: `[ ] +14 dBm | [ ] +20 dBm | [ ] +22 dBm`

---

## 3. Test Observations

| Run # | Physical Distance (m) | Packets Sent | Packets Received | Packet Loss % | Avg RSSI (dBm) | Avg SNR (dB) | Notes / Obstacles |
|---|---|---|---|---|---|---|---|
| 1 | 100m | 50 | 50 | 0% | -65 dBm | +8 dB | Baseline clear view |
| 2 | 500m | 50 | | | | | |
| 3 | 1000m | 50 | | | | | |
| 4 | 2000m | 50 | | | | | |

---

## 4. Battery & Power Logs (Over Time)

*Record battery drain and solar charging behavior during longer exposure runs.*

- **Initial Battery Voltage / %**: `V / %`
- **Solar Panel Voltage (Peak Sun)**: `V`
- **Final Battery Voltage / %**: `V / %`
- **Active Current Draw (Peak TX)**: `mA`
- **Sleep Current Draw**: `uA`
