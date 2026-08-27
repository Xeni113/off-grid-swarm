#ifndef MOCK_WIRE_H
#define MOCK_WIRE_H

#ifdef TARGET_NATIVE

#include <cstdint>

// Mock Arduino Wire (TwoWire) for the native test harness.
//
// Behavior:
//  - beginTransmission/write/endTransmission record every byte into a write
//    log (assertable by tests) and always report success.
//  - requestFrom(addr, n) pops up to n bytes from a scripted FIFO response
//    queue (seeded by the test via push()/clear()). If the queue is empty,
//    available() returns 0 and read() returns 0xFF, which the drivers treat
//    as a failed transaction (mirrors an I2C NACK/timeout).
class MockWire {
public:
    void begin(int sda = -1, int scl = -1) {}

    void beginTransmission(uint8_t addr) { _txAddr = addr; _txLen = 0; }
    void write(uint8_t b) {
        if (_txLen < 32) _txBuf[_txLen++] = b;
        if (_txLogLen < 128) _txLog[_txLogLen++] = b;
    }
    uint8_t endTransmission() { return 0; } // 0 = success

    void requestFrom(uint8_t addr, uint8_t n) {
        _rxLen = 0;
        _rxPos = 0;
        for (uint8_t i = 0; i < n; i++) {
            if (_queueLen == 0) break;
            _rxBuf[_rxLen++] = _queue[_queuePos++];
            _queueLen--;
        }
    }
    uint8_t available() { return _rxLen - _rxPos; }
    uint8_t read() { return (_rxPos < _rxLen) ? _rxBuf[_rxPos++] : 0xFF; }

    // ---- Test helpers ----
    void clear() { _queueLen = 0; _queuePos = 0; _txLen = 0; _txLogLen = 0; }
    // Append bytes to the response FIFO (must fit in 256).
    void push(const uint8_t* data, size_t n) {
        for (size_t i = 0; i < n && (_queuePos + _queueLen) < 256; i++)
            _queue[_queuePos + _queueLen++] = data[i];
    }
    // Last transmission buffer (the register/cmd just written).
    uint8_t txBuffer(uint8_t i) const { return (i < _txLen) ? _txBuf[i] : 0xFF; }
    uint8_t txLength() const { return _txLen; }
    // Full write log since clear(): every byte ever written.
    bool wroteByte(uint8_t b) const {
        for (uint8_t i = 0; i < _txLogLen; i++)
            if (_txLog[i] == b) return true;
        return false;
    }

private:
    uint8_t _txAddr = 0;
    uint8_t _txBuf[32];
    uint8_t _txLen = 0;
    uint8_t _txLog[128];
    uint8_t _txLogLen = 0;
    uint8_t _queue[256];
    uint16_t _queuePos = 0;
    uint16_t _queueLen = 0;
    uint8_t _rxBuf[64];
    uint8_t _rxLen = 0;
    uint8_t _rxPos = 0;
};

inline MockWire Wire;

#endif // TARGET_NATIVE

#endif // MOCK_WIRE_H
