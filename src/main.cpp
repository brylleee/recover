#include <WiFi.h>

#include "Arduino.h"

#include "SD_MMC.h"

#include "DHT.h"
#include <MPU6050_light.h>
#include <Wire.h>

#include <MQGasKit.h>

#include "esp_camera.h"
#include "servers.h"
#include "config.h"

void initTB6612FNG();
void initCamera();
void initSD();
void initDHT();
void initMPU();
void initLEDS();
void initMQ();

MQGasKit mq135(MQ135_PIN, MQ135);
MQGasKit mq2(MQ2_PIN, MQ2);
DHT dht(DHT22_PIN, DHT_TYPE);

float temp = 0;
float humid = 0;

float co_ppm = 0;
float lpg_ppm = 0;
float smoke_ppm = 0;
float co2_ppm = 0;
float nh3_ppm = 0;

float orientation_x = 0;
float orientation_y = 0;
float orientation_z = 0;
float acceleration = 0;

bool lights = 0;
bool buzzer = 0;
bool emergency = 0;
bool stdby = 0;

IPAddress apIP(192, 168, 4, 1);

SemaphoreHandle_t mutex = NULL;
MPU6050 mpu(Wire);

void setup() {
    Serial.begin(115200);
    Serial.setDebugOutput(false);

    initSD();
    initDHT();
    initLEDS();
    initTB6612FNG();
    initMPU();  
    initCamera();

    Serial.println("[+] Allocating mutex...");
    mutex = xSemaphoreCreateMutex();
    if(mutex == NULL) {
        Serial.println("[!] Unable to create mutex!");
        return;
    }

    Serial.println("[+] Setting up WiFi...");
    WiFi.mode(WIFI_AP);
    WiFi.softAPConfig(apIP, apIP, IPAddress(255, 255, 255, 0));
    WiFi.softAP(SSID, PASSWD);

    Serial.print("[+] Camera Stream Ready! Go to: http://");
    Serial.println(WiFi.localIP());
    
    Serial.println("[+] Starting camera streaming...");
    startCameraServer();
    Serial.println("[+] Starting control server handler...");
    startControlServer();
    Serial.println("[+] Starting sensor data streaming...");
    startSensorServer();
}

void loop() {
    delay(100);
    mpu.update();

    if(xSemaphoreTake(mutex, portMAX_DELAY) == pdTRUE) {
        temp = dht.readTemperature();
        humid = dht.readHumidity();

        orientation_x = mpu.getAngleX();
        orientation_y = mpu.getAngleY();
        orientation_z = mpu.getAngleZ();

        acceleration = sqrt(pow(mpu.getAccX(), 2) + pow(mpu.getAccY(), 2)) * 9.81;

        co_ppm = mq2.getPPM("CO");
        lpg_ppm = mq2.getPPM("LPG");
        smoke_ppm = mq2.getPPM("Smoke");
        co2_ppm = mq135.getPPM("CO2");
        nh3_ppm = mq135.getPPM("NH3");

        lights = digitalRead(LEDS_PIN);
        buzzer = digitalRead(BUZZER_PIN);

        xSemaphoreGive(mutex);
    }
}

// --------------

void initSD() {
    Serial.println("[+] SD Card initializing...");
    SD_MMC.setPins(39, 38, 40);
    if(!SD_MMC.begin("/sdcard", true)) {
        Serial.println("[!] SD Card cannot be initialized!");
    }
}

void initTB6612FNG() {
    Serial.println("[+] Setting up TB6612FNG pinouts...");

    // TB16612FNG Setup
    pinMode(LTRACK_SPEED_PIN, OUTPUT);
    pinMode(LTRACK_INA_PIN, OUTPUT);
    pinMode(LTRACK_INB_PIN, OUTPUT);
    pinMode(RTRACK_SPEED_PIN, OUTPUT);
    pinMode(RTRACK_INA_PIN, OUTPUT);
    pinMode(RTRACK_INB_PIN, OUTPUT);

    digitalWrite(LTRACK_INA_PIN, LOW);
    digitalWrite(LTRACK_INB_PIN, LOW);
    digitalWrite(RTRACK_INA_PIN, LOW);
    digitalWrite(RTRACK_INB_PIN, LOW);
}

void initCamera() {
    Serial.println("[+] Setting up CAM pinouts...");
    camera_config_t config;

    config.ledc_channel = LEDC_CHANNEL_0;
    config.ledc_timer = LEDC_TIMER_0;
    config.pin_d0 = Y2_GPIO_NUM;
    config.pin_d1 = Y3_GPIO_NUM;
    config.pin_d2 = Y4_GPIO_NUM;
    config.pin_d3 = Y5_GPIO_NUM;
    config.pin_d4 = Y6_GPIO_NUM;
    config.pin_d5 = Y7_GPIO_NUM;
    config.pin_d6 = Y8_GPIO_NUM;
    config.pin_d7 = Y9_GPIO_NUM;
    config.pin_xclk = XCLK_GPIO_NUM;
    config.pin_pclk = PCLK_GPIO_NUM;
    config.pin_vsync = VSYNC_GPIO_NUM;
    config.pin_href = HREF_GPIO_NUM;
    config.pin_sccb_sda = SIOD_GPIO_NUM;
    config.pin_sccb_scl = SIOC_GPIO_NUM;
    config.pin_pwdn = PWDN_GPIO_NUM;
    config.pin_reset = RESET_GPIO_NUM;

    config.xclk_freq_hz = 10000000; // Dropped to 10MHz for stability
    config.pixel_format = PIXFORMAT_JPEG; 
    

    config.frame_size = FRAMESIZE_VGA; // 640x480 (Safe start)
    config.jpeg_quality = 10;
    config.fb_count = 2;
    
    // Camera init
    esp_err_t err = esp_camera_init(&config);
    if (err != ESP_OK) {
        Serial.printf("[!] Camera init failed with error 0x%x", err);
        return;
    }

    // --- OV3660 FIXES ---
    sensor_t * s = esp_camera_sensor_get();
    if (s->id.PID == OV3660_PID) {
        s->set_vflip(s, 1);
        s->set_brightness(s, 1);
        s->set_saturation(s, 0);
    }
}

void initMPU() {
    Serial.println("[+] Setting up MPU6050 pinouts...");
    // MPU6050 Setup
    Wire.begin(2, 1);
    byte status = mpu.begin();
    Serial.print(F("MPU6050 status: "));
    Serial.println(status);
    mpu.calcOffsets();
}

void initLEDS() {
    Serial.println("[+] Setting up LEDs...");
    pinMode(LEDS_PIN, OUTPUT);
    digitalWrite(LEDS_PIN, LOW);
}

void initDHT() {
    Serial.println("[+] Setting up MPU6050 pinouts...");
    dht.begin();
}

void initMQ() {
    Serial.println("[+] Setting up MQ Gas sensors pinouts...");
    pinMode(MQ2_PIN, INPUT);
    pinMode(MQ135_PIN, INPUT);

    Serial.println("[+] Calibrating MQ sensors...");
    mq2.calibrate();
    mq135.calibrate();
}