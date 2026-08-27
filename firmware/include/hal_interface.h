#ifndef HAL_INTERFACE_H
#define HAL_INTERFACE_H

// ESP32-WROOM-32 + E22-400T22S (UART) + BMP280 + MPU6050 + JSN-SR04T + Neo-6M GPS
// [FROZEN HARDWARE V1.0 — DO NOT MODIFY]
#if defined(TARGET_ESP32)
#include <Arduino.h>

namespace HAL {
    // E22-400T22S LoRa UART Pins (HardwareSerial2)
    constexpr int LORA_TX = 13;          // UART2 TX → E22 RXD
    constexpr int LORA_RX = 14;          // UART2 RX ← E22 TXD
    constexpr int LORA_AUX = 4;          // Module status/interrupt (input)
    constexpr int LORA_M0 = 27;          // Mode select bit 0
    constexpr int LORA_M1 = 26;          // Mode select bit 1

    // I2C Pins (shared BMP280 + MPU6050)
    constexpr int I2C_SDA = 21;          // I2C data
    constexpr int I2C_SCL = 22;          // I2C clock

    // JSN-SR04T Ultrasonic Pins
    constexpr int ULTRASONIC_TRIG = 5;   // Trigger output
    constexpr int ULTRASONIC_ECHO = 18;  // Echo input

    // Neo-6M GPS UART Pins (HardwareSerial1)
    constexpr int GPS_UART_RX = 16;      // UART1 RX (NMEA input from GPS TX)
    constexpr int GPS_UART_TX = 17;      // UART1 TX (config output to GPS RX, optional)

    // Power Management Pins
    constexpr int BATTERY_ADC = 36;      // ADC1_CH0 — Li-ion voltage divider (100k/100k)
    constexpr int SOLAR_ADC = 39;        // ADC1_CH3 — Solar voltage divider (200k/100k)
    constexpr int VEXT_CTRL = 25;        // N-MOSFET gate — HIGH = sensors ON, LOW = OFF

    // Status LED
    constexpr int LED_STATUS = 2;        // 330Ω → LED → GND

    // TODO_HARDWARE_ASSIGNMENT_REQUIRED: Enclosure switch pin (reed/microswitch)
    // Not yet assigned in frozen V1 hardware map. When fitted:
    //   - Input with internal pull-up
    //   - LOW = lid closed, HIGH = lid open
    //   - Enable via serial command ENC=1 after fitting
    constexpr int ENCLOSURE_SWITCH = -1; // UNASSIGNED — do not use until hardware fitted
}

// Native Host Mocking Configurations
#elif defined(TARGET_NATIVE)

#include <cstdint>
#include <string>
#include <iostream>

namespace HAL {
    // Mock Pins (matching frozen V1 hardware)
    constexpr int LORA_TX = 13;
    constexpr int LORA_RX = 14;
    constexpr int LORA_AUX = 4;
    constexpr int LORA_M0 = 27;
    constexpr int LORA_M1 = 26;
    constexpr int I2C_SDA = 21;
    constexpr int I2C_SCL = 22;
    constexpr int ULTRASONIC_TRIG = 5;
    constexpr int ULTRASONIC_ECHO = 18;
    constexpr int GPS_UART_RX = 16;
    constexpr int GPS_UART_TX = 17;
    constexpr int BATTERY_ADC = 36;
    constexpr int SOLAR_ADC = 39;
    constexpr int VEXT_CTRL = 25;
    constexpr int LED_STATUS = 2;
    constexpr int ENCLOSURE_SWITCH = -1; // UNASSIGNED
}

#else
#error "Build target must be defined (TARGET_ESP32 or TARGET_NATIVE)"
#endif

#endif // HAL_INTERFACE_H
