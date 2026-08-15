#include "asset_protection/gps_interface.h"
#include "hal_interface.h"

#if defined(TARGET_ESP32)
#include <Arduino.h>
#else
#include "mocks/Arduino.h"
#endif

namespace ap {

bool GpsInterface::begin() {
#if defined(TARGET_ESP32)
    // UART1 on the GPS pins at 9600 8N1 (typical for u-blox / ATGM336H).
    Serial1.begin(9600, SERIAL_8N1, HAL::GPS_UART_RX, HAL::GPS_UART_TX);
    _available = true;
#else
    _available = false;
#endif
    _lineLen = 0;
    return _available;
}

bool GpsInterface::poll(geo::Location& out, gps::FixQuality& fix, uint32_t nowMs) {
    (void)nowMs;
    _newFix = false;
#if defined(TARGET_ESP32)
    while (Serial1.available() > 0) {
        char c = (char)Serial1.read();
        if (c == '\n') {
            if (_lineLen > 0) {
                _line[_lineLen] = '\0';
                gps::NmeaResult r = _parser.parse(std::string(_line, _lineLen));
                if (r.parsed && r.location.isReasonable()) {
                    _lastLoc = r.location;
                    _lastFix = r.fix;
                    _newFix = true;
                }
            }
            _lineLen = 0;
        } else if (c != '\r' && _lineLen < GPS_LINE_MAX - 1) {
            _line[_lineLen++] = c;
        }
    }
#endif
    if (_newFix) {
        out = _lastLoc;
        fix = _lastFix;
        return true;
    }
    return false;
}

bool GpsInterface::lastFix(geo::Location& out, gps::FixQuality& fix) const {
    if (!_available) return false;
    out = _lastLoc;
    fix = _lastFix;
    return _lastLoc.isReasonable();
}

} // namespace ap
