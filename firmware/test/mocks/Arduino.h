#ifndef MOCK_ARDUINO_H
#define MOCK_ARDUINO_H

#ifdef TARGET_NATIVE

#include <cstdint>
#include <string>
#include <iostream>
#include <chrono>
#include <thread>
#include <algorithm>
#include <cmath>

// Standard Arduino Types
typedef std::string String;
typedef bool boolean;
typedef uint8_t byte;

// Arduino Constants
#define HIGH 0x1
#define LOW  0x0

#define INPUT 0x0
#define OUTPUT 0x1
#define INPUT_PULLUP 0x2

#define LSBFIRST 0
#define MSBFIRST 1

// Mock Arduino Functions
inline void pinMode(int pin, int mode) {}
inline void digitalWrite(int pin, int val) {}
inline int digitalRead(int pin) { return LOW; }
inline int analogRead(int pin) { return 2048; } // Mid-scale ADC
inline void delay(unsigned long ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}
inline void delayMicroseconds(unsigned int us) {
    std::this_thread::sleep_for(std::chrono::microseconds(us));
}
inline unsigned long millis() {
    auto now = std::chrono::steady_clock::now();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch());
    return ms.count();
}
inline unsigned long micros() {
    auto now = std::chrono::steady_clock::now();
    auto us = std::chrono::duration_cast<std::chrono::microseconds>(now.time_since_epoch());
    return us.count();
}
inline unsigned long pulseIn(int pin, int state, unsigned long timeout = 1000000L) {
    // Return a default mock echo duration (e.g. corresponding to ~1.5 meters)
    // Speed of sound = 343 m/s = 0.0343 cm/us
    // Distance = (time * 0.0343) / 2 => time = (Distance * 2) / 0.0343
    // For 150 cm => (150 * 2) / 0.0343 ~ 8746 us
    return 8746;
}

// Mock Serial implementation
class MockSerial {
public:
    void begin(unsigned long baud) {}
    void print(const char* s) { std::cout << s; }
    void print(String s) { std::cout << s; }
    void print(int n) { std::cout << n; }
    void print(unsigned int n) { std::cout << n; }
    void print(long n) { std::cout << n; }
    void print(unsigned long n) { std::cout << n; }
    void print(double n) { std::cout << n; }
    void println(const char* s) { std::cout << s << std::endl; }
    void println(String s) { std::cout << s << std::endl; }
    void println(int n) { std::cout << n << std::endl; }
    void println(unsigned int n) { std::cout << n << std::endl; }
    void println(long n) { std::cout << n << std::endl; }
    void println(unsigned long n) { std::cout << n << std::endl; }
    void println(double n) { std::cout << n << std::endl; }
    void println() { std::cout << std::endl; }
    int available() { return 0; }
    int read() { return -1; }
};

inline MockSerial Serial;

#endif // TARGET_NATIVE

#endif // MOCK_ARDUINO_H
