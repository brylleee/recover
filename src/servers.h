#pragma once

#include <esp_http_server.h>

extern httpd_handle_t stream_httpd;
extern httpd_handle_t control_httpd;

void startCameraServer();
void startControlServer();
void startSensorServer();