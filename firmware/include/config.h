#pragma once
#include <Arduino.h>

#ifndef NODE_ROLE
#define NODE_ROLE 1
#endif

#ifndef NODE_ID
#define NODE_ID 1
#endif

#ifndef NODE_LABEL
#define NODE_LABEL "BUOY_01"
#endif

#ifndef MESH_MAX_HOPS
#define MESH_MAX_HOPS 3
#endif

static constexpr bool IS_BUOY = (NODE_ROLE == 1);
static constexpr uint8_t LOCAL_NODE_ID = static_cast<uint8_t>(NODE_ID);

// RA-02 SX1278 SPI (VSPI)
static constexpr int PIN_LORA_SCK  = 18;
static constexpr int PIN_LORA_MISO = 19;
static constexpr int PIN_LORA_MOSI = 23;
static constexpr int PIN_LORA_NSS  = 27;
static constexpr int PIN_LORA_RST  = 14;
static constexpr int PIN_LORA_DIO0 = 26;

// Shared I2C: BMP280 + MPU6050
static constexpr int PIN_I2C_SDA = 21;
static constexpr int PIN_I2C_SCL = 22;

// JSN-SR04T
static constexpr int PIN_TRIG = 32;
static constexpr int PIN_ECHO = 33;

// NEO-7M GPS UART1
static constexpr int PIN_GPS_RX = 16;
static constexpr int PIN_GPS_TX = 17;

// Battery divider (100k/100k on ADC1; tie to GND if unused)
static constexpr int PIN_VBAT_ADC = 34;
static constexpr int PIN_LED      = 2;

// Radio config (433.92 MHz India ISM allocation)
static constexpr long    LORA_FREQUENCY_HZ     = 433920000L;
static constexpr int     LORA_TX_POWER_DBM     = 2;
static constexpr long    LORA_BANDWIDTH_HZ     = 125000L;
static constexpr int     LORA_SPREADING_FACTOR = 9;
static constexpr int     LORA_CODING_RATE      = 5;
static constexpr uint8_t LORA_SYNC_WORD        = 0x34;

// Hydrology config
static constexpr float SENSOR_HEIGHT_CM  = 100.0f;
static constexpr float WARNING_STAGE_CM  = 50.0f;
static constexpr float CRITICAL_STAGE_CM = 70.0f;

// Timing config
static constexpr uint32_t SENSOR_INTERVAL_MS    = 2000;
static constexpr uint32_t TELEMETRY_INTERVAL_MS = 15000;
static constexpr uint32_t GPS_BAUD              = 9600;
static constexpr uint32_t SERIAL_BAUD           = 115200;
static constexpr uint32_t SEQ_SAVE_STRIDE       = 32;

// Fault bitmask
static constexpr uint16_t FAULT_ULTRASONIC = 0x0001;
static constexpr uint16_t FAULT_IMU        = 0x0002;
static constexpr uint16_t FAULT_BAROMETER  = 0x0004;
static constexpr uint16_t FAULT_GPS        = 0x0008;
static constexpr uint16_t FAULT_LORA       = 0x0010;