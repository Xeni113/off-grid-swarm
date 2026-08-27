#include "drivers/ms5837.h"

bool MS5837Driver::writeCmd(uint8_t cmd) {
    Wire.beginTransmission(I2C_ADDR);
    Wire.write(cmd);
    return Wire.endTransmission() == 0;
}

bool MS5837Driver::readBytes(uint8_t reg, uint8_t* out, uint8_t n) {
    Wire.beginTransmission(I2C_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission() != 0) return false;
    Wire.requestFrom(I2C_ADDR, n);
    if (Wire.available() < n) return false; // NACK/timeout: no data on the bus
    for (uint8_t i = 0; i < n; i++) out[i] = Wire.read();
    return true;
}

// CRC-4 over the 16 PROM bytes (polynomial 0x3000), datasheet algorithm.
// The CRC bits in word 0 [15:12] are excluded and word 7 is zeroed before
// computing — otherwise the stored CRC corrupts its own check.
uint8_t MS5837Driver::crc4(const uint16_t prom[8]) {
    uint16_t p[8];
    for (uint8_t i = 0; i < 8; i++) p[i] = prom[i];
    p[0] &= 0x0FFF; // drop the stored CRC nibble
    p[7] = 0;

    uint16_t n_rem = 0;
    for (uint8_t i = 0; i < 16; i++) {
        n_rem ^= (i % 2 == 1) ? (uint16_t)(p[i >> 1] & 0x00FF)
                              : (uint16_t)(p[i >> 1] >> 8);
        for (uint8_t n_bit = 8; n_bit > 0; n_bit--) {
            if (n_rem & 0x8000) {
                n_rem = (n_rem << 1) ^ 0x3000;
            } else {
                n_rem = (n_rem << 1);
            }
        }
    }
    return (uint8_t)((n_rem >> 12) & 0x000F);
}

bool MS5837Driver::begin() {
    // Reset per datasheet
    if (!writeCmd(CMD_RESET)) return false;
    delay(10);

    // Read the 8 PROM words (factory calibration + CRC)
    for (uint8_t i = 0; i < 8; i++) {
        uint8_t b[2];
        if (!readBytes(PROM_READ_BASE + i * 2, b, 2)) return false;
        _prom[i] = (uint16_t)((b[0] << 8) | b[1]);
    }

    // CRC-4 gate: a corrupted PROM (bad part / failed read) must fail begin().
    uint8_t crcStored = (uint8_t)(_prom[0] >> 12);
    if (crc4(_prom) != crcStored) {
        _initialized = false;
        return false;
    }

    // Model gate: only a genuine MS5837-30BA is fitted (BOM row 15).
    // 30BA sensitivity word 1 lies in [26000, 37000]; other values indicate
    // a 02BA part, an MS5637, or a bogus reading.
    if (_prom[1] < SENS_30BA_MIN || _prom[1] > SENS_30BA_MAX) {
        _initialized = false;
        return false;
    }

    _initialized = true;
    return true;
}

bool MS5837Driver::read() {
    if (!_initialized) return false;

    // D1 (pressure) conversion, OSR 8192
    if (!writeCmd(CMD_CONVERT_D1_OSR8192)) return false;
    delay(20); // datasheet max conversion time at OSR 8192
    uint8_t d1b[3];
    if (!readBytes(CMD_ADC_READ, d1b, 3)) return false;

    // D2 (temperature) conversion, OSR 8192
    if (!writeCmd(CMD_CONVERT_D2_OSR8192)) return false;
    delay(20);
    uint8_t d2b[3];
    if (!readBytes(CMD_ADC_READ, d2b, 3)) return false;

    uint32_t d1 = ((uint32_t)d1b[0] << 16) | ((uint32_t)d1b[1] << 8) | d1b[2];
    uint32_t d2 = ((uint32_t)d2b[0] << 16) | ((uint32_t)d2b[1] << 8) | d2b[2];

    calculate(d1, d2);
    _lastReadOk = true;
    return true;
}

// Simplified model + second-order temperature compensation, MS5837-30BA
// branch (transcribed from the BlueRobotics reference; see header).
// All intermediates are positive in the operating range used by the tests.
void MS5837Driver::calculate(uint32_t d1, uint32_t d2) {
    int32_t dT = (int32_t)d2 - (int32_t)_prom[5] * 256;

    // First-order terms (30BA constants)
    int64_t sens = (int64_t)_prom[1] * 32768 + ((int64_t)_prom[3] * dT) / 256;
    int64_t off  = (int64_t)_prom[2] * 65536 + ((int64_t)_prom[4] * dT) / 128;
    int32_t temp = 2000 + (int32_t)((int64_t)dT * _prom[6] / 8388608); // centi-C

    // Second-order compensation
    int64_t ti = 0, offi = 0, sensi = 0;
    if (temp / 100 < 20) {
        ti = (3 * (int64_t)dT * dT) / 8589934592LL;
        offi = (3 * (int64_t)(temp - 2000) * (temp - 2000)) / 2;
        sensi = (5 * (int64_t)(temp - 2000) * (temp - 2000)) / 8;
        if (temp / 100 < -15) {
            offi += 7 * (int64_t)(temp + 1500) * (temp + 1500);
            sensi += 4 * (int64_t)(temp + 1500) * (temp + 1500);
        }
    } else if (temp / 100 >= 20) {
        ti = (2 * (int64_t)dT * dT) / 137438953472LL;
        offi = ((int64_t)(temp - 2000) * (temp - 2000)) / 16;
    }

    int64_t off2 = off - offi;
    int64_t sens2 = sens - sensi;
    int32_t temp2 = temp - (int32_t)ti;
    int32_t p = (int32_t)(((int64_t)d1 * sens2 / 2097152 - off2) / 8192);

    _temperatureC = temp2 / 100.0f;
    _pressureMbar = p / 10.0f; // 30BA: raw integer is 0.1 mbar
}
