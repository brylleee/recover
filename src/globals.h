#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

extern SemaphoreHandle_t mutex;

// Sensor data:
extern float temp;
extern float humid;

extern float co_ppm;
extern float lpg_ppm;
extern float smoke_ppm;
extern float co2_ppm;
extern float nh3_ppm;

extern float orientation_x;
extern float orientation_y;
extern float orientation_z;
extern float acceleration;

extern bool lights;
extern bool buzzer;
extern bool emergency;
extern bool stdby;