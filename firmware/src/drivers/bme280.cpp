#include "drivers/bme280.h"

bool BME280Driver::writeReg(uint8_t reg, uint8_t val) {
    Wire.beginTransmission(I2C_ADDR);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission() == 0;
}

bool BME280Driver::readBytes(uint8_t reg, uint8_t* out, uint8_t n) {
    Wire.beginTransmission(I2C_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission() != 0) return false;
    Wire.requestFrom(I2C_ADDR, n);
    if (Wire.available() < n) return false; // NACK/timeout
    for (uint8_t i = 0; i < n; i++) out[i] = Wire.read();
    return true;
}

bool BME280Driver::begin() {
    // Chip-id gate: a BMP280 (0x58), MS5611 or empty bus must fail begin().
    uint8_t id;
    if (!readBytes(REG_CHIPID, &id, 1)) return false;
    if (id != CHIP_ID_EXPECTED) return false;

    // Calibration: registers 0x88..0xA1 (26 bytes). Bytes 0..23 hold
    // dig_T1..P9; byte 24 is reserved 0xA0; byte 25 (register 0xA1) is dig_H1.
    // Then 0xE1..0xE7 (7 bytes: dig_H2..H6, nibble-packed).
    uint8_t b[26];
    if (!readBytes(0x88, b, 26)) return false;
    auto u16le = [&](uint8_t i) { return (uint16_t)(b[i] | (b[i + 1] << 8)); };
    auto s16le = [&](uint8_t i) { return (int16_t)u16le(i); };

    _cal.T1 = u16le(0);
    _cal.T2 = s16le(2);
    _cal.T3 = s16le(4);
    _cal.P1 = u16le(6);
    _cal.P2 = s16le(8);
    _cal.P3 = s16le(10);
    _cal.P4 = s16le(12);
    _cal.P5 = s16le(14);
    _cal.P6 = s16le(16);
    _cal.P7 = s16le(18);
    _cal.P8 = s16le(20);
    _cal.P9 = s16le(22);
    _cal.H1 = b[25]; // register 0xA1 (b[24] is the reserved 0xA0 byte)

    uint8_t h[7];
    if (!readBytes(0xE1, h, 7)) return false;
    _cal.H2 = (int16_t)(h[0] | (h[1] << 8));
    _cal.H3 = h[2];
    // dig_H4 = signed high byte << 4 | low nibble (Adafruit/Bosch decode)
    _cal.H4 = ((int8_t)h[3] << 4) | (h[4] & 0x0F);
    _cal.H5 = ((int8_t)h[5] << 4) | (h[4] >> 4);
    _cal.H6 = (int8_t)h[6];

    // Configure: humidity oversampling 1x, forced mode, filter off.
    if (!writeReg(REG_CTRL_HUM, 0x01)) return false;
    if (!writeReg(REG_CONFIG, 0x00)) return false;
    if (!writeReg(REG_CTRL_MEAS, CTRL_MEAS_FORCED_1X)) return false;

    _initialized = true;
    return true;
}

bool BME280Driver::read() {
    if (!_initialized) return false;

    // Re-trigger forced measurement (sensor sleeps between measurements).
    if (!writeReg(REG_CTRL_MEAS, CTRL_MEAS_FORCED_1X)) return false;
    delay(5); // t_meas ~2.3 ms typical at 1x oversampling; 5 ms margin

    // 8-byte data block: press msb/lsb/xlsb, temp msb/lsb/xlsb, hum msb/lsb.
    uint8_t d[8];
    if (!readBytes(REG_PRESS_MSB, d, 8)) return false;

    uint32_t adcP = ((uint32_t)d[0] << 16 | (uint32_t)d[1] << 8 | d[2]) >> 4;
    uint32_t adcT = ((uint32_t)d[3] << 16 | (uint32_t)d[4] << 8 | d[5]) >> 4;
    uint16_t adcH = (uint16_t)((d[6] << 8) | d[7]);

    compensate(adcT, adcP, adcH);
    _lastReadOk = true;
    return true;
}

void BME280Driver::compensate(uint32_t adcT, uint32_t adcP, uint16_t adcH) {
    // Temperature (int32, datasheet). t_fine feeds pressure and humidity.
    int32_t v1 = (int32_t)(((adcT >> 3) - (_cal.T1 << 1)) * _cal.T2) >> 11;
    int32_t v2 = (int32_t)((((adcT >> 4) - _cal.T1) * ((adcT >> 4) - _cal.T1)) >> 12) * _cal.T3 >> 14;
    _tFine = v1 + v2;
    _temperatureC = (float)((_tFine * 5 + 128) >> 8) / 100.0f;

    // Pressure (int64, Adafruit/Bosch transcription; datasheet-exact).
    int64_t var1 = (int64_t)_tFine - 128000;
    int64_t var2 = var1 * var1 * _cal.P6 + (var1 * _cal.P5) * 131072
                 + ((int64_t)_cal.P4) * 34359738368LL;
    var1 = ((var1 * var1 * _cal.P3) / 256 + var1 * _cal.P2 * 4096);
    var1 = ((((int64_t)1) << 47) + var1) * _cal.P1 / (((int64_t)1) << 33);
    if (var1 != 0) {
        int64_t v4 = 1048576 - (int64_t)adcP;
        v4 = ((v4 * 2147483648LL - var2) * 3125) / var1;
        var1 = ((int64_t)_cal.P9 * (v4 / 8192) * (v4 / 8192)) / 33554432;
        var2 = ((int64_t)_cal.P8 * v4) / 524288;
        v4 = ((v4 + var1 + var2) / 256) + ((int64_t)_cal.P7) * 16;
        _pressurePa = (float)((double)v4 / 256.0);
    } else {
        _pressurePa = 0.0f;
    }

    // Humidity (int32, Adafruit/Bosch transcription).
    int32_t h = _tFine - 76800;
    h = (((((adcH << 14) - (_cal.H4 << 20) - (_cal.H5 * h)) + 16384) >> 15)
         * (((((((h * _cal.H6) >> 10) * (((h * _cal.H3) >> 11) + 32768)) >> 10)
            + 2097152) * _cal.H2 + 8192) >> 14));
    h = h - (((((h >> 15) * (h >> 15)) >> 7) * _cal.H1) >> 4);
    if (h < 0) h = 0;
    if (h > 419430400) h = 419430400;
    _humidityPct = (float)((uint32_t)h >> 12) / 1024.0f;
}
