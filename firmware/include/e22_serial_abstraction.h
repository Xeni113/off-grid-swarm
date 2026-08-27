#ifndef E22_SERIAL_ABSTRACTION_H
#define E22_SERIAL_ABSTRACTION_H

// ---------------------------------------------------------------------------
// E22 Serial Abstraction — wraps HardwareSerial2 on ESP32, mock on native.
//
// The EBYTE E22-400T22S is a UART-transparent LoRa module. In Normal Mode
// (M0=0, M1=0) every byte written to the UART TX pin is transmitted over
// the air; received bytes appear on the UART RX pin. Configuration (frequency,
// SF, power, sync word, etc.) is done via AT commands in Configuration Mode
// (M0=0, M1=1).
//
// This abstraction provides a thin wrapper so the lora_manager can operate
// the module identically on ESP32 and native (test) builds.
// ---------------------------------------------------------------------------

#include "hal_interface.h"

#if defined(TARGET_ESP32)
#include <Arduino.h>
// ESP32 HardwareSerial is already declared; we use Serial2 for the E22.
#else
// Native mock: no real UART; everything is handled by the test harness.
#endif

namespace e22 {

// AT command timeout (ms) for configuration mode round-trips.
constexpr uint32_t AT_TIMEOUT_MS = 500;

// E22 mode select pins are managed by this abstraction so the lora_manager
// doesn't need to touch GPIO directly.

/// Enter Configuration Mode (M0=LOW, M1=HIGH).
/// Waits for AUX to go HIGH before returning.
inline void enterConfigMode() {
#if defined(TARGET_ESP32)
    digitalWrite(HAL::LORA_M0, LOW);
    digitalWrite(HAL::LORA_M1, HIGH);
    delay(10); // >2 ms per datasheet
    // Wait for AUX HIGH (module ready)
    uint32_t start = millis();
    while (digitalRead(HAL::LORA_AUX) == LOW) {
        if (millis() - start > AT_TIMEOUT_MS) break;
        delay(1);
    }
#else
    // Native: no GPIO
#endif
}

/// Enter Normal Mode (M0=LOW, M1=LOW).
inline void enterNormalMode() {
#if defined(TARGET_ESP32)
    digitalWrite(HAL::LORA_M0, LOW);
    digitalWrite(HAL::LORA_M1, LOW);
    delay(10); // >2 ms per datasheet
    // Wait for AUX HIGH (module ready)
    uint32_t start = millis();
    while (digitalRead(HAL::LORA_AUX) == LOW) {
        if (millis() - start > AT_TIMEOUT_MS) break;
        delay(1);
    }
#else
    // Native: no GPIO
#endif
}

/// Enter Sleep Mode (M0=HIGH, M1=HIGH). Lowest power state.
inline void enterSleepMode() {
#if defined(TARGET_ESP32)
    digitalWrite(HAL::LORA_M0, HIGH);
    digitalWrite(HAL::LORA_M1, HIGH);
    delay(10);
#else
    // Native: no GPIO
#endif
}

/// Initialize the E22 module GPIO pins and enter Normal Mode.
/// Does NOT configure radio parameters (use configureAt() for that).
inline void initPins() {
#if defined(TARGET_ESP32)
    pinMode(HAL::LORA_M0, OUTPUT);
    pinMode(HAL::LORA_M1, OUTPUT);
    pinMode(HAL::LORA_AUX, INPUT);
    enterNormalMode();
#else
    // Native: no GPIO
#endif
}

/// Send an AT command string and read the response.
/// Returns true if the response contains "OK".
/// Used for radio parameter configuration (frequency, SF, power, etc.).
inline bool sendAtCommand(const char* cmd, uint32_t timeoutMs = AT_TIMEOUT_MS) {
#if defined(TARGET_ESP32)
    enterConfigMode();
    // Flush any stale data
    while (Serial2.available()) Serial2.read();
    // Send AT command
    Serial2.print(cmd);
    Serial2.print("\r\n");
    // Wait for response
    uint32_t start = millis();
    char response[64] = {0};
    size_t idx = 0;
    while ((millis() - start) < timeoutMs) {
        while (Serial2.available() && idx < sizeof(response) - 1) {
            char c = (char)Serial2.read();
            response[idx++] = c;
            if (c == '\n') break;
        }
        if (idx > 0 && response[idx - 1] == '\n') break;
        delay(1);
    }
    enterNormalMode();
    // Check for "OK" in response
    return (strstr(response, "OK") != nullptr);
#else
    (void)cmd; (void)timeoutMs;
    return true; // Native: mock always succeeds
#endif
}

/// Write raw bytes to the E22 UART (transmitted over the air in Normal Mode).
inline size_t write(const uint8_t* data, size_t len) {
#if defined(TARGET_ESP32)
    return Serial2.write(data, len);
#else
    (void)data; (void)len;
    return len; // Native: mock always succeeds
#endif
}

/// Write a null-terminated string to the E22 UART.
inline size_t writeString(const char* str) {
#if defined(TARGET_ESP32)
    return Serial2.print(str);
#else
    (void)str;
    return strlen(str);
#endif
}

/// Read available bytes from the E22 UART (received over the air).
/// Returns number of bytes actually read.
inline size_t read(uint8_t* buf, size_t maxLen) {
#if defined(TARGET_ESP32)
    size_t avail = Serial2.available();
    if (avail == 0) return 0;
    size_t toRead = (avail < maxLen) ? avail : maxLen;
    return Serial2.readBytes(buf, toRead);
#else
    (void)buf; (void)maxLen;
    return 0; // Native: no real UART
#endif
}

/// Number of bytes available for reading.
inline size_t available() {
#if defined(TARGET_ESP32)
    return Serial2.available();
#else
    return 0;
#endif
}

} // namespace e22

#endif // E22_SERIAL_ABSTRACTION_H
