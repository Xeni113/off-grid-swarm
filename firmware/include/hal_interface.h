#ifndef HAL_INTERFACE_H
#define HAL_INTERFACE_H

// ESP32-S3 Specific Configurations
#if defined(TARGET_ESP32)
#include <Arduino.h>

// Pin Definitions for ESP32-S3 DevKitC-1 + SX1262 + MPU6050 + JSN-SR04T
namespace HAL {
    // SX1262 LoRa SPI Pins
    constexpr int LORA_NSS = 8;
    constexpr int LORA_RESET = 12;
    constexpr int LORA_BUSY = 13;
    constexpr int LORA_DIO1 = 14;
    constexpr int LORA_SCK = 9;
    constexpr int LORA_MISO = 11;
    constexpr int LORA_MOSI = 10;

    // MPU6050 I2C Pins
    constexpr int I2C_SDA = 4;
    constexpr int I2C_SCL = 5;

    // JSN-SR04T Ultrasonic Pins
    constexpr int ULTRASONIC_TRIG = 6;
    constexpr int ULTRASONIC_ECHO = 7;

    // Power Management Pins
    constexpr int BATTERY_ADC = 2;       // ADC channel for LiFePO4 battery voltage divider
    constexpr int SOLAR_ADC = 1;         // ADC channel for solar panel voltage divider
    constexpr int VEXT_CTRL = 15;        // Active high/low control to enable peripheral Vext power rails

    // Asset-protection add-ons (PROPOSED V1.1 pins — not in the frozen 13-pin map
    // or the V1 BOM; the software degrades gracefully when absent). See
    // docs/ASSET_PROTECTION_THREAT_MODEL.md for the hardware note.
    constexpr int ENCLOSURE_SWITCH = 16; // reed/microswitch on lid: INPUT_PULLUP, LOW = lid closed
    constexpr int RECOVERY_LED = 18;     // recovery beacon LED (strobe)
    constexpr int RECOVERY_BUZZER = 21;  // recovery buzzer (active, via N-MOS)
    constexpr int GPS_UART_RX = 47;      // GPS serial RX (UART1) — hardware not in BOM
    constexpr int GPS_UART_TX = 48;      // GPS serial TX (UART1) — hardware not in BOM
}

// Native Host Mocking Configurations
#elif defined(TARGET_NATIVE)

#include <cstdint>
#include <string>
#include <iostream>

namespace HAL {
    // Mock Pins (just dummy indices)
    constexpr int LORA_NSS = 8;
    constexpr int LORA_RESET = 12;
    constexpr int LORA_BUSY = 13;
    constexpr int LORA_DIO1 = 14;
    constexpr int LORA_SCK = 9;
    constexpr int LORA_MISO = 11;
    constexpr int LORA_MOSI = 10;
    constexpr int I2C_SDA = 4;
    constexpr int I2C_SCL = 5;
    constexpr int ULTRASONIC_TRIG = 6;
    constexpr int ULTRASONIC_ECHO = 7;
    constexpr int BATTERY_ADC = 2;
    constexpr int SOLAR_ADC = 1;
    constexpr int VEXT_CTRL = 15;
    constexpr int ENCLOSURE_SWITCH = 16;
    constexpr int RECOVERY_LED = 18;
    constexpr int RECOVERY_BUZZER = 21;
    constexpr int GPS_UART_RX = 47;
    constexpr int GPS_UART_TX = 48;
}

#else
#error "Build target must be defined (TARGET_ESP32 or TARGET_NATIVE)"
#endif

#endif // HAL_INTERFACE_H
