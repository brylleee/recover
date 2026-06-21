#include "esp_camera.h"
#include "img_converters.h"
#include "esp_timer.h"
#include "esp_http_server.h"
#include "Arduino.h"
#include "SD_MMC.h"
#include "fb_gfx.h"
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"

#include "globals.h"

#include "config.h"
#include "servers.h"

#include <ArduinoJson.h>
#include "logging.h"

httpd_handle_t app_httpd = NULL; 

// Target speeds requested by the phone
int target_motor_l = 0;
int target_motor_r = 0;

static esp_err_t ws_handler(httpd_req_t *req) {
    if (req->method == HTTP_GET) return ESP_OK;

    httpd_ws_frame_t ws_pkt;
    uint8_t *buf = NULL;
    memset(&ws_pkt, 0, sizeof(httpd_ws_frame_t));
    ws_pkt.type = HTTPD_WS_TYPE_TEXT;

    esp_err_t ret = httpd_ws_recv_frame(req, &ws_pkt, 0);
    if (ret != ESP_OK) return ret;

    if (ws_pkt.len > 0) {
        buf = (uint8_t*)calloc(1, ws_pkt.len + 1);
        if (buf == NULL) return ESP_ERR_NO_MEM;
        
        ws_pkt.payload = buf;
        ret = httpd_ws_recv_frame(req, &ws_pkt, ws_pkt.len);
        
        if (ret == ESP_OK) {
            StaticJsonDocument<256> doc;
            DeserializationError error = deserializeJson(doc, buf);

            if (!error) {
                // --- Update Target Speeds ---
                if (doc.containsKey("motor_l")) {
                    udp_log("motor l");
                    long val = doc["motor_l"];
                    target_motor_l = val * (MOTOR_MAX_PWM / 10);
                }

                if (doc.containsKey("motor_r")) {
                    udp_log("motor r");
                    long val = doc["motor_r"];
                    target_motor_r = val * (MOTOR_MAX_PWM / 10);
                }

                // --- LIGHTS & BUZZER (Instant) ---
                if (doc.containsKey("lights")) {
                    udp_log("lights on");
                    analogWrite(LEDS_PIN, 255 - ((uint8_t)(doc["lights"])));
                }
                if (doc.containsKey("buzzer")) {
                    udp_log("buzzer on");
                    analogWrite(BUZZER_PIN, doc["buzzer"]);
                }
            } else {
                Serial.println("Failed to parse JSON command");
                udp_log("Failed to parse JSON command");
            }
        }
        free(buf);
    }
    return ret;
}

void motor_control_task(void *pvParameters) {
    while(true) {
        if (target_motor_l > 0) {
            digitalWrite(LTRACK_INA_PIN, HIGH);
            digitalWrite(LTRACK_INB_PIN, LOW);
            analogWrite(LTRACK_SPEED_PIN, target_motor_l);
        } else if (target_motor_l < 0) {
            digitalWrite(LTRACK_INA_PIN, LOW);
            digitalWrite(LTRACK_INB_PIN, HIGH);
            analogWrite(LTRACK_SPEED_PIN, abs(target_motor_l));
        } else {
            digitalWrite(LTRACK_INA_PIN, LOW);
            digitalWrite(LTRACK_INB_PIN, LOW);
            analogWrite(LTRACK_SPEED_PIN, 0);
        }

        if (target_motor_r > 0) {
            digitalWrite(RTRACK_INA_PIN, HIGH);
            digitalWrite(RTRACK_INB_PIN, LOW);
            analogWrite(RTRACK_SPEED_PIN, target_motor_r);
        } else if (target_motor_r < 0) {
            digitalWrite(RTRACK_INA_PIN, LOW);
            digitalWrite(RTRACK_INB_PIN, HIGH);
            analogWrite(RTRACK_SPEED_PIN, abs(target_motor_r));
        } else {
            digitalWrite(RTRACK_INA_PIN, LOW);
            digitalWrite(RTRACK_INB_PIN, LOW);
            analogWrite(RTRACK_SPEED_PIN, 0);
        }

        vTaskDelay(10 / portTICK_PERIOD_MS); 
    }
}

// FreeRTOS Task to push sensor data
void sensor_update_task(void *pvParameters) {
    while (true) {
        if (app_httpd == NULL) {
            vTaskDelay(1000 / portTICK_PERIOD_MS);
            continue;
        }

        StaticJsonDocument<384> doc; // Buffer for sensor JSON

        if (xSemaphoreTake(mutex, portMAX_DELAY) == pdTRUE) {
            doc["temp"]         = temp;
            doc["humid"]        = humid;
            doc["acceleration"] = acceleration;
            doc["x"]            = orientation_x;
            doc["y"]            = orientation_y;
            doc["z"]            = orientation_z;
            doc["co"]           = co_ppm;
            doc["lpg"]          = lpg_ppm;
            doc["smoke"]        = smoke_ppm;
            doc["co2"]          = co2_ppm;
            doc["nh3"]          = nh3_ppm;
            
            xSemaphoreGive(mutex);
        }

        char json_str[384];
        size_t len = serializeJson(doc, json_str);

        // Prepare the WebSocket frame
        httpd_ws_frame_t ws_pkt;
        memset(&ws_pkt, 0, sizeof(httpd_ws_frame_t));
        ws_pkt.payload = (uint8_t*)json_str;
        ws_pkt.len = len;
        ws_pkt.type = HTTPD_WS_TYPE_TEXT;

        // Broadcast to all active WebSocket clients
        size_t max_clients = 8;
        int client_fds[8];
        size_t clients = max_clients;
        
        if (httpd_get_client_list(app_httpd, &clients, client_fds) == ESP_OK) {
            for (size_t i = 0; i < clients; ++i) {
                int sock = client_fds[i];
                // Check if the client is connected via WebSocket
                if (httpd_ws_get_fd_info(app_httpd, sock) == HTTPD_WS_CLIENT_WEBSOCKET) {
                    httpd_ws_send_frame_async(app_httpd, sock, &ws_pkt);
                }
            }
        }

        // Push data every 100ms (10Hz)
        vTaskDelay(100 / portTICK_PERIOD_MS); 
    }
}

static esp_err_t stream_handler(httpd_req_t *req){
  camera_fb_t * fb = NULL;
  esp_err_t res = ESP_OK;
  size_t _jpg_buf_len = 0;
  uint8_t * _jpg_buf = NULL;
  char * part_buf[64];

  res = httpd_resp_set_type(req, _STREAM_CONTENT_TYPE);
  if(res != ESP_OK){
    return res;
  }

  while(true){
    vTaskDelay(30);
    fb = esp_camera_fb_get();
    if (!fb) {
      Serial.println("Camera capture failed");
      res = ESP_FAIL;
    } else {
      if(fb->format != PIXFORMAT_JPEG){
        bool jpeg_converted = frame2jpg(fb, 80, &_jpg_buf, &_jpg_buf_len);
        esp_camera_fb_return(fb);
        fb = NULL;
        if(!jpeg_converted){
          Serial.println("JPEG compression failed");
          res = ESP_FAIL;
        }
      } else {
        _jpg_buf_len = fb->len;
        _jpg_buf = fb->buf;
      }
    }
    if(res == ESP_OK){
      size_t hlen = snprintf((char *)part_buf, 64, _STREAM_PART, _jpg_buf_len);
      res = httpd_resp_send_chunk(req, (const char *)part_buf, hlen);
    }
    if(res == ESP_OK){
      res = httpd_resp_send_chunk(req, (const char *)_jpg_buf, _jpg_buf_len);
    }
    if(res == ESP_OK){
      res = httpd_resp_send_chunk(req, _STREAM_BOUNDARY, strlen(_STREAM_BOUNDARY));
    }
    if(fb){
      esp_camera_fb_return(fb);
      fb = NULL;
      _jpg_buf = NULL;
    } else if(_jpg_buf){
      free(_jpg_buf);
      _jpg_buf = NULL;
    }
    if(res != ESP_OK){
      break;
    }
  }
  return res;
}

static esp_err_t profontwindows_handler(httpd_req_t* req) {
  esp_err_t res = ESP_OK;

  res = httpd_resp_set_type(req, _FONT_CONTENT_TYPE);
  if(res != ESP_OK) {
    return res;
  }

  res = httpd_resp_set_status(req, HTTPD_200);
  if(res != ESP_OK) {
    return res;
  }
  
  httpd_resp_send(req, profont, sizeof(profont) / sizeof(uint8_t));

  return ESP_OK;
}

static esp_err_t index_handler(httpd_req_t* req) {
  esp_err_t res = ESP_OK;

  res = httpd_resp_set_type(req, _INDEX_CONTENT_TYPE);
  if(res != ESP_OK) {
    return res;
  }

  res = httpd_resp_set_status(req, HTTPD_200);
  if(res != ESP_OK) {
    return res;
  }

  httpd_resp_send(req, index_page, sizeof(index_page) / sizeof(char));

  return ESP_OK;
}

httpd_handle_t stream_httpd = NULL; 

void startCameraServer() {
    httpd_config_t config_app = HTTPD_DEFAULT_CONFIG();
    config_app.server_port = 80;
    config_app.ctrl_port = 32768;
    config_app.max_uri_handlers = 8; 

    httpd_uri_t index_uri = {
        .uri       = "/",
        .method    = HTTP_GET,
        .handler   = index_handler,
        .user_ctx  = NULL
    };

    httpd_uri_t profontwindows_uri = {
        .uri       = "/profont.woff",
        .method    = HTTP_GET,
        .handler   = profontwindows_handler,
        .user_ctx  = NULL
    };

    httpd_uri_t ws_uri = {
        .uri        = "/ws",
        .method     = HTTP_GET,
        .handler    = ws_handler,
        .user_ctx   = NULL,
        .is_websocket = true
    };

    if (httpd_start(&app_httpd, &config_app) == ESP_OK) {
        httpd_register_uri_handler(app_httpd, &index_uri);
        httpd_register_uri_handler(app_httpd, &profontwindows_uri);
        httpd_register_uri_handler(app_httpd, &ws_uri);
        
        Serial.println("Control/WS Server Started on Port 80");
        udp_log("Control/WS Server Started on Port 80");
        
        xTaskCreatePinnedToCore(sensor_update_task, "SensorTask", 4096, NULL, 1, NULL, 1);
        xTaskCreatePinnedToCore(motor_control_task, "MotorTask", 2048, NULL, 2, NULL, 1);
      }

    httpd_config_t config_stream = HTTPD_DEFAULT_CONFIG();
    config_stream.server_port = 81;
    config_stream.ctrl_port = 32769;

    httpd_uri_t stream_uri = {
        .uri       = "/stream",
        .method    = HTTP_GET,
        .handler   = stream_handler,
        .user_ctx  = NULL
    };

    if (httpd_start(&stream_httpd, &config_stream) == ESP_OK) {
        httpd_register_uri_handler(stream_httpd, &stream_uri);
        Serial.println("Camera Stream Server Started on Port 81");
        udp_log("Camera Stream Server Started on Port 81");
    }
}