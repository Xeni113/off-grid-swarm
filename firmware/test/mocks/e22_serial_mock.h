#ifndef MOCK_E22_SERIAL_H
#define MOCK_E22_SERIAL_H

// ---------------------------------------------------------------------------
// Native mock for e22_serial_abstraction.h
//
// On the native (test) build the E22 module doesn't exist. The mock records
// transmit bytes so unit tests can verify what was sent, and can inject
// receive bytes so unit tests can verify receive-path parsing.
// ---------------------------------------------------------------------------

#ifdef TARGET_NATIVE

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace e22 {

static std::string _mockTxBuf;
static std::string _mockRxBuf;

/// Clear all mock state (call in setUp).
inline void mockClear() {
    _mockTxBuf.clear();
    _mockRxBuf.clear();
}

/// Inject bytes that the next read() call will return.
inline void mockInjectRx(const uint8_t* data, size_t len) {
    _mockRxBuf.append((const char*)data, len);
}

inline void mockInjectRxStr(const std::string& s) {
    _mockRxBuf.append(s);
}

/// Get all bytes that were transmitted since the last mockClear().
inline const std::string& mockGetTx() {
    return _mockTxBuf;
}

// --- Mock implementations of the namespace functions ---

inline void enterConfigMode() {}
inline void enterNormalMode() {}
inline void enterSleepMode() {}
inline void initPins() {}

inline bool sendAtCommand(const char* cmd, uint32_t timeoutMs = 500) {
    (void)cmd; (void)timeoutMs;
    return true;
}

inline size_t write(const uint8_t* data, size_t len) {
    _mockTxBuf.append((const char*)data, len);
    return len;
}

inline size_t writeString(const char* str) {
    _mockTxBuf.append(str);
    return strlen(str);
}

inline size_t read(uint8_t* buf, size_t maxLen) {
    if (_mockRxBuf.empty()) return 0;
    size_t toRead = (_mockRxBuf.size() < maxLen) ? _mockRxBuf.size() : maxLen;
    std::memcpy(buf, _mockRxBuf.data(), toRead);
    _mockRxBuf.erase(0, toRead);
    return toRead;
}

inline size_t available() {
    return _mockRxBuf.size();
}

} // namespace e22

#endif // TARGET_NATIVE
#endif // MOCK_E22_SERIAL_H
