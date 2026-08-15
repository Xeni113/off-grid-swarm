#ifndef MOCK_ADAFRUIT_MPU6050_H
#define MOCK_ADAFRUIT_MPU6050_H

#ifdef TARGET_NATIVE

#include <cstdint>

// Enums and structs for Adafruit MPU6050
typedef enum {
    MPU6050_RANGE_2_G = 0,
    MPU6050_RANGE_4_G,
    MPU6050_RANGE_8_G,
    MPU6050_RANGE_16_G
} mpu6050_accel_range_t;

typedef enum {
    MPU6050_RANGE_250_DEG = 0,
    MPU6050_RANGE_500_DEG,
    MPU6050_RANGE_1000_DEG,
    MPU6050_RANGE_2000_DEG
} mpu6050_gyro_range_t;

typedef enum {
    MPU6050_BAND_260_HZ = 0,
    MPU6050_BAND_184_HZ,
    MPU6050_BAND_94_HZ,
    MPU6050_BAND_44_HZ,
    MPU6050_BAND_21_HZ,
    MPU6050_BAND_10_HZ,
    MPU6050_BAND_5_HZ
} mpu6050_bandwidth_t;

struct sensors_vec_t {
    float x;
    float y;
    float z;
};

struct sensors_event_t {
    sensors_vec_t acceleration;
    sensors_vec_t gyro;
    float temperature;
};

class Adafruit_MPU6050 {
public:
    Adafruit_MPU6050() {}

    bool begin(uint8_t i2c_addr = 0x68, void* wire_interface = nullptr, int32_t sensor_id = 0) {
        return true;
    }

    void setAccelerometerRange(mpu6050_accel_range_t range) {}
    void setGyroRange(mpu6050_gyro_range_t range) {}
    void setFilterBandwidth(mpu6050_bandwidth_t bandwidth) {}

    bool getEvent(sensors_event_t* accel, sensors_event_t* gyro, sensors_event_t* temp) {
        // Provide normal gravity vectors and standard room temp
        accel->acceleration.x = 0.0f;
        accel->acceleration.y = 0.0f;
        accel->acceleration.z = 9.81f; // gravity pointing down Z axis

        gyro->gyro.x = 0.0f;
        gyro->gyro.y = 0.0f;
        gyro->gyro.z = 0.0f;

        temp->temperature = 25.0f;
        return true;
    }
};

#endif // TARGET_NATIVE

#endif // MOCK_ADAFRUIT_MPU6050_H
