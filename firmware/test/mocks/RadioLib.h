#ifndef MOCK_RADIOLIB_H
#define MOCK_RADIOLIB_H

#ifdef TARGET_NATIVE

#include <cstdint>
#include <string>
#include <vector>

// Status codes
#define RADIOLIB_ERR_NONE 0
#define RADIOLIB_ERR_TX_TIMEOUT -1
#define RADIOLIB_ERR_RX_TIMEOUT -2
#define RADIOLIB_ERR_CRC_MISMATCH -3

class Module {
public:
    Module(int cs, int irq, int rst, int busy) {}
};

class SX1262 {
private:
    Module* _mod;
    std::vector<uint8_t> _rx_buffer;
    std::string _last_tx;
    bool _is_receiving = false;
    uint8_t _sf = 9;      // adaptive-link applied spreading factor
    int8_t _power = 20;   // adaptive-link applied output power (dBm)
    int _setOutputPowerCalls = 0;
    int _setSpreadingFactorCalls = 0;

public:
    SX1262(Module* mod) : _mod(mod) {}

    int16_t begin(float freq = 434.0, float bw = 125.0, uint8_t sf = 9, uint8_t cr = 7, uint8_t syncWord = 0x12, int8_t power = 10, uint16_t preambleLength = 8) {
        _sf = sf;
        _power = power;
        return RADIOLIB_ERR_NONE;
    }

    // Adaptive-link radio controls (real RadioLib SX1262 API):
    // setOutputPower applies immediately; setSpreadingFactor reconfigures the
    // modem (both TX and RX path on the SX1262).
    int16_t setOutputPower(int8_t power) {
        _power = power;
        ++_setOutputPowerCalls;
        return RADIOLIB_ERR_NONE;
    }

    int16_t setSpreadingFactor(uint8_t sf) {
        _sf = sf;
        ++_setSpreadingFactorCalls;
        return RADIOLIB_ERR_NONE;
    }

    // Test accessors: last applied radio settings and call counts.
    uint8_t mockAppliedSf() const { return _sf; }
    int8_t mockAppliedPower() const { return _power; }
    int mockSetOutputPowerCalls() const { return _setOutputPowerCalls; }
    int mockSetSpreadingFactorCalls() const { return _setSpreadingFactorCalls; }

    int16_t transmit(const std::string& str) {
        _last_tx = str;
        return RADIOLIB_ERR_NONE;
    }

    int16_t transmit(uint8_t* data, size_t len) {
        _last_tx.assign((const char*)data, len);
        return RADIOLIB_ERR_NONE;
    }

    // Test helper: the payload of the most recent transmit() call.
    const std::string& mockLastTransmit() const {
        return _last_tx;
    }

    int16_t startReceive() {
        _is_receiving = true;
        return RADIOLIB_ERR_NONE;
    }

    int16_t sleep() {
        _is_receiving = false;
        return RADIOLIB_ERR_NONE;
    }

    int16_t readData(uint8_t* data, size_t len) {
        size_t copy_len = (len < _rx_buffer.size()) ? len : _rx_buffer.size();
        for (size_t i = 0; i < copy_len; ++i) {
            data[i] = _rx_buffer[i];
        }
        _rx_buffer.clear();
        return RADIOLIB_ERR_NONE;
    }

    size_t getPacketLength() {
        return _rx_buffer.size();
    }

    float getRSSI() {
        return -85.5f;
    }

    float getSNR() {
        return 8.0f;
    }

    // Helper for injecting test data in unit tests
    void mockInjectReceivedPacket(const std::string& data) {
        _rx_buffer.assign(data.begin(), data.end());
    }
};

#endif // TARGET_NATIVE

#endif // MOCK_RADIOLIB_H
