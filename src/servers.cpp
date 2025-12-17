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

httpd_handle_t stream_httpd = NULL;
httpd_handle_t control_httpd = NULL;
httpd_handle_t sensor_httpd = NULL;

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
    delay(100);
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

  size_t chunk_size = 512;
  char* chunk_buffer = (char*)malloc(chunk_size);

  File index = SD_MMC.open("/profont.woff", FILE_READ);
  while(index.available()) {
    size_t bytes_read = index.read((uint8_t*)chunk_buffer, chunk_size);

    if(bytes_read > 0) {
      httpd_resp_send_chunk(req, chunk_buffer, bytes_read);
    }
  }

  free(chunk_buffer);
  index.close();

  httpd_resp_send_chunk(req, NULL, 0);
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

  size_t chunk_size = 512;
  char* chunk_buffer = (char*)malloc(chunk_size);

  File index = SD_MMC.open("/index.html", FILE_READ);
  while(index.available()) {
    size_t bytes_read = index.read((uint8_t*)chunk_buffer, chunk_size);

    if(bytes_read > 0) {
      httpd_resp_send_chunk(req, chunk_buffer, bytes_read);
    }
  }

  free(chunk_buffer);
  index.close();

  httpd_resp_send_chunk(req, NULL, 0);
  return ESP_OK;
}

void startCameraServer() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port = 80;

  httpd_uri_t stream_uri = {
    .uri       = "/stream",
    .method    = HTTP_GET,
    .handler   = stream_handler,
    .user_ctx  = NULL
  };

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
  
  if(httpd_start(&stream_httpd, &config) == ESP_OK) {
    httpd_register_uri_handler(stream_httpd, &stream_uri);
    httpd_register_uri_handler(stream_httpd, &index_uri);
    httpd_register_uri_handler(stream_httpd, &profontwindows_uri);
  }
}

// ------------------

// Read and return sensor data
static esp_err_t readsensors_handler(httpd_req_t* req) {
  esp_err_t err = ESP_OK;

  httpd_resp_set_hdr(req, "Content-Type", "text/event-stream");
  httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
  httpd_resp_set_hdr(req, "Connection", "keep-alive");
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

  const char* sensor_data_fmt = "data: temp=%.2f&humid=%.2f&acceleration=%.1f&x=%.2f&y=%.2f&z=%.2f&co=%.1f&lpg=%1.f&smoke=%.1f&co2=%.1f&nh3=%.1f&lights=%d&buzzer=%d\n\n";
  char sensor_data[200];
  int len;

  while(true) {
    if(xSemaphoreTake(mutex, portMAX_DELAY) == pdTRUE) {
      len = snprintf(sensor_data, sizeof(sensor_data), sensor_data_fmt, temp, humid, acceleration, 
        orientation_x, orientation_y, orientation_z, 
        co_ppm, lpg_ppm, smoke_ppm, co2_ppm, nh3_ppm, 
        lights, buzzer
      );
      
      xSemaphoreGive(mutex);
    }

    esp_err_t res = httpd_resp_send_chunk(req, sensor_data, len);

    if(res != ESP_OK) {
      break;
    }

    delay(100);
  }

  return ESP_OK;
}

// Receive and process commands
static esp_err_t command_handler(httpd_req_t* req) {
  esp_err_t err = ESP_OK;

  size_t query_len = httpd_req_get_url_query_len(req) + 1;
  char query_str[70];

  //motor_l=100&motor_2=100&lights=1&buzzer=1&stdby=0&emergency=0
  if(query_len > 1 && query_len < sizeof(query_str)) {
    char query_val[10];

    httpd_req_get_url_query_str(req, query_str, query_len);

    if(httpd_query_key_value(query_str, "lights", query_val, sizeof(query_val)) == ESP_OK) {
      analogWrite(LEDS_PIN, strtoul(query_val, NULL, 10));
    }

    if(httpd_query_key_value(query_str, "buzzer", query_val, sizeof(query_val)) == ESP_OK) {
      analogWrite(BUZZER_PIN, strtoul(query_val, NULL, 10));
    }

    if(httpd_query_key_value(query_str, "motor_l", query_val, sizeof(query_val)) == ESP_OK) {
      long val = strtol(query_val, NULL, 10);

      analogWrite(LTRACK_SPEED_PIN, abs(val) * (MOTOR_MAX_PWM/10));

      if(val > 0) {
        digitalWrite(LTRACK_INA_PIN, HIGH);
        digitalWrite(LTRACK_INB_PIN, LOW);
      } else if(val < 0) {
        digitalWrite(LTRACK_INA_PIN, LOW);
        digitalWrite(LTRACK_INB_PIN, HIGH);
      } else {
        analogWrite(LTRACK_SPEED_PIN, 0);
      }
    }
     
    if(httpd_query_key_value(query_str, "motor_r", query_val, sizeof(query_val)) == ESP_OK) {
       long val = strtol(query_val, NULL, 10);

      analogWrite(RTRACK_SPEED_PIN, abs(val) * (MOTOR_MAX_PWM/10));

      if(val > 0) {
        digitalWrite(RTRACK_INA_PIN, LOW);
        digitalWrite(RTRACK_INB_PIN, HIGH);
      } else if(val < 0) {
        digitalWrite(RTRACK_INA_PIN, HIGH);
        digitalWrite(RTRACK_INB_PIN, LOW);
      } else {
        analogWrite(RTRACK_SPEED_PIN, 0);
      }
    }
    
    // STDBY

    // EMERGENCY
  }

  httpd_resp_send(req, "", 0);
  return ESP_OK;
}

void startSensorServer() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port = 81;
  config.ctrl_port = 32769;
  
  httpd_uri_t sensor_uri = {
    .uri        = "/sensor",
    .method     = HTTP_GET,
    .handler    = readsensors_handler,
    .user_ctx   = NULL
  };

  if(httpd_start(&sensor_httpd, &config) == ESP_OK) {
    httpd_register_uri_handler(sensor_httpd, &sensor_uri);
  }
}

void startControlServer() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port = 82;
  config.ctrl_port = 32770;

  httpd_uri_t command_uri = {
    .uri        = "/cmd",
    .method     = HTTP_GET,
    .handler    = command_handler,
    .user_ctx   = NULL
  };

  if(httpd_start(&control_httpd, &config) == ESP_OK) {
    httpd_register_uri_handler(control_httpd, &command_uri);
  }
}