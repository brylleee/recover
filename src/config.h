#ifndef CONFIG_H
#define CONFIG_H

// TB6612FNG Pins
#define RTRACK_SPEED_PIN  47
#define RTRACK_INA_PIN    42
#define RTRACK_INB_PIN    41
#define LTRACK_SPEED_PIN  21
#define LTRACK_INA_PIN    45
#define LTRACK_INB_PIN    48
#define MOTOR_MAX_PWM    190

// MPU6050
#define MPU_SCL_PIN   1
#define MPU_SDA_PIN   2

// MQXX Sensors
#define MQ2_PIN      20
#define MQ135_PIN    19

#define LEDS_PIN      0
#define BUZZER_PIN   14

#define DHT_TYPE  DHT22
#define DHT22_PIN     3

// S3 Camera Pins
#define PWDN_GPIO_NUM  -1
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM  15
#define SIOD_GPIO_NUM  4
#define SIOC_GPIO_NUM  5
#define Y9_GPIO_NUM    16
#define Y8_GPIO_NUM    17
#define Y7_GPIO_NUM    18
#define Y6_GPIO_NUM    12
#define Y5_GPIO_NUM    10
#define Y4_GPIO_NUM    8
#define Y3_GPIO_NUM    9
#define Y2_GPIO_NUM    11
#define VSYNC_GPIO_NUM 6
#define HREF_GPIO_NUM  7
#define PCLK_GPIO_NUM  13

// Web servers
#define PART_BOUNDARY "123456789000000000000987654321"

static const char* _INDEX_CONTENT_TYPE = "text/html; charset=UTF-8";
static const char* _FONT_CONTENT_TYPE = "application/font-sfnt";

static const char* _STREAM_CONTENT_TYPE = "multipart/x-mixed-replace;boundary=" PART_BOUNDARY;
static const char* _STREAM_BOUNDARY = "\r\n--" PART_BOUNDARY "\r\n";
static const char* _STREAM_PART = "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n";

// SD Card Pins
#define SD_DATA 40
#define SD_CLK  39
#define CD_CMD  38

#define SSID     "RECOVER_0"
#define PASSWD   "recover@"

#endif