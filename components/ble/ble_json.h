#pragma once

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "nvs_storage.h"
#include "pcf85263a.h"
#include "power_management.h"

esp_err_t ble_parse_datetime_json(const char *json, pcf85263a_datetime_t *datetime);
esp_err_t ble_parse_power_settings_json(const char *json, power_management_settings_t *settings);
esp_err_t ble_parse_pomodoro_settings_json(const char *json, nvs_storage_pomodoro_duration_t *settings);
esp_err_t ble_get_power_settings_json(char *json_buf, size_t json_buf_size, size_t *json_len);
esp_err_t ble_get_pomodoro_settings_json(char *json_buf, size_t json_buf_size, size_t *json_len);
