#include "ble_json.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "cJSON.h"
#include "esp_log.h"

#define TAG "BLE"

bool ble_json_get_int(const cJSON *object, const char *name, int *value)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, name);
    if (!cJSON_IsNumber(item)) {
        return false;
    }

    *value = item->valueint;
    return true;
}

bool ble_json_get_string(const cJSON *object, const char *name, const char **value)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, name);
    if (!cJSON_IsString(item) || item->valuestring == NULL) {
        return false;
    }

    *value = item->valuestring;
    return true;
}

bool ble_parse_hhmm_string(const char *value, uint8_t *hour, uint8_t *minute)
{
    if (value == NULL || hour == NULL || minute == NULL || strlen(value) != 4U) {
        return false;
    }

    if (value[0] < '0' || value[0] > '9' ||
        value[1] < '0' || value[1] > '9' ||
        value[2] < '0' || value[2] > '9' ||
        value[3] < '0' || value[3] > '9') {
        return false;
    }

    uint8_t parsed_hour = (uint8_t)((value[0] - '0') * 10 + (value[1] - '0'));
    uint8_t parsed_minute = (uint8_t)((value[2] - '0') * 10 + (value[3] - '0'));

    if (parsed_hour > 23 || parsed_minute > 59) {
        return false;
    }

    *hour = parsed_hour;
    *minute = parsed_minute;
    return true;
}

esp_err_t ble_parse_power_settings_json(const char *json, power_management_settings_t *settings)
{
    cJSON *root = NULL;
    const char *start_time = "0000";
    const char *stop_time = "0000";
    uint8_t start_hour = 0;
    uint8_t start_minute = 0;
    uint8_t stop_hour = 0;
    uint8_t stop_minute = 0;
    int low_power = 0;
    int auto_sleep = 0;
    int charge_threshold = 0;

    if (json == NULL || settings == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    root = cJSON_Parse(json);
    if (root == NULL) {
        ESP_LOGW(TAG, "Invalid power settings JSON");
        return ESP_ERR_INVALID_ARG;
    }

    if (!ble_json_get_string(root, "start_time", &start_time) ||
        !ble_json_get_string(root, "stop_time", &stop_time) ||
        !ble_json_get_int(root, "low_power", &low_power) ||
        !ble_json_get_int(root, "auto_sleep", &auto_sleep) ||
        !ble_json_get_int(root, "charge_thresh", &charge_threshold)) {
        cJSON_Delete(root);
        ESP_LOGW(TAG, "Power settings JSON missing required fields");
        return ESP_ERR_INVALID_ARG;
    }

    if (!ble_parse_hhmm_string(start_time, &start_hour, &start_minute) ||
        !ble_parse_hhmm_string(stop_time, &stop_hour, &stop_minute)) {
        cJSON_Delete(root);
        ESP_LOGW(TAG, "Power settings time value out of range");
        return ESP_ERR_INVALID_ARG;
    }

    cJSON_Delete(root);

    if ((low_power != 0 && low_power != 1) ||
        (auto_sleep != 0 && auto_sleep != 1) ||
        charge_threshold < 0 || charge_threshold > 100) {
        ESP_LOGW(TAG, "Power settings value out of range");
        return ESP_ERR_INVALID_ARG;
    }

    settings->auto_lightsleep = low_power != 0;
    settings->auto_sleep = auto_sleep != 0;
    settings->charge_threshold = (uint8_t)charge_threshold;
    settings->sleep_start_hour = start_hour;
    settings->sleep_start_minute = start_minute;
    settings->sleep_end_hour = stop_hour;
    settings->sleep_end_minute = stop_minute;
    return ESP_OK;
}

esp_err_t ble_get_power_settings_json(char *json_buf, size_t json_buf_size, size_t *json_len)
{
    power_management_settings_t settings;
    int written = 0;

    if (json_buf == NULL || json_len == NULL || json_buf_size == 0U) {
        return ESP_ERR_INVALID_ARG;
    }

    (void)power_management_load_settings(&settings);

    written = snprintf(json_buf,
                       json_buf_size,
                       "{\"start_time\":\"%02u%02u\",\"stop_time\":\"%02u%02u\",\"low_power\":%u,\"auto_sleep\":%u,\"charge_thresh\":%u}",
                       settings.sleep_start_hour,
                       settings.sleep_start_minute,
                       settings.sleep_end_hour,
                       settings.sleep_end_minute,
                       settings.auto_lightsleep ? 1U : 0U,
                       settings.auto_sleep ? 1U : 0U,
                       settings.charge_threshold);
    if (written < 0 || (size_t)written >= json_buf_size) {
        return ESP_ERR_NO_MEM;
    }

    *json_len = (size_t)written;
    return ESP_OK;
}

esp_err_t ble_parse_pomodoro_settings_json(const char *json, nvs_storage_pomodoro_duration_t *settings)
{
    cJSON *root = NULL;
    int focus_min = 0;
    int rest_min = 0;

    if (json == NULL || settings == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    root = cJSON_Parse(json);
    if (root == NULL) {
        ESP_LOGW(TAG, "Invalid pomodoro settings JSON");
        return ESP_ERR_INVALID_ARG;
    }

    if (!ble_json_get_int(root, "focus_min", &focus_min) ||
        !ble_json_get_int(root, "rest_min", &rest_min)) {
        cJSON_Delete(root);
        ESP_LOGW(TAG, "Pomodoro settings JSON missing required fields");
        return ESP_ERR_INVALID_ARG;
    }

    cJSON_Delete(root);

    if (focus_min <= 0 || focus_min > UINT8_MAX ||
        rest_min <= 0 || rest_min > UINT8_MAX) {
        ESP_LOGW(TAG, "Pomodoro settings value out of range");
        return ESP_ERR_INVALID_ARG;
    }

    settings->focus_min = (uint8_t)focus_min;
    settings->rest_min = (uint8_t)rest_min;
    return ESP_OK;
}

esp_err_t ble_get_pomodoro_settings_json(char *json_buf, size_t json_buf_size, size_t *json_len)
{
    nvs_storage_pomodoro_duration_t settings = {
        .focus_min = NVS_STORAGE_DEFAULT_FOCUS_MIN,
        .rest_min = NVS_STORAGE_DEFAULT_REST_MIN,
    };
    int written = 0;

    if (json_buf == NULL || json_len == NULL || json_buf_size == 0U) {
        return ESP_ERR_INVALID_ARG;
    }

    (void)nvs_storage_get_pomodoro_duration(&settings);

    written = snprintf(json_buf,
                       json_buf_size,
                       "{\"focus_min\":%u,\"rest_min\":%u}",
                       settings.focus_min,
                       settings.rest_min);
    if (written < 0 || (size_t)written >= json_buf_size) {
        return ESP_ERR_NO_MEM;
    }

    *json_len = (size_t)written;
    return ESP_OK;
}

esp_err_t ble_parse_datetime_json(const char *json, pcf85263a_datetime_t *datetime)
{
    cJSON *root = cJSON_Parse(json);
    if (root == NULL) {
        ESP_LOGW(TAG, "Invalid datetime JSON");
        return ESP_ERR_INVALID_ARG;
    }

    const cJSON *date = cJSON_GetObjectItemCaseSensitive(root, "date");
    const cJSON *time = cJSON_GetObjectItemCaseSensitive(root, "time");
    const cJSON *weekday = cJSON_GetObjectItemCaseSensitive(root, "weekday");
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    int second = 0;
    int weekday_index = 0;

    if (!cJSON_IsObject(date) ||
        !ble_json_get_int(date, "year", &year) ||
        !ble_json_get_int(date, "month", &month) ||
        !ble_json_get_int(date, "day", &day) ||
        !cJSON_IsObject(time) ||
        !ble_json_get_int(time, "hour", &hour) ||
        !ble_json_get_int(time, "minute", &minute) ||
        !ble_json_get_int(time, "second", &second) ||
        !cJSON_IsObject(weekday) ||
        !ble_json_get_int(weekday, "index", &weekday_index)) {
        cJSON_Delete(root);
        ESP_LOGW(TAG, "Datetime JSON missing required fields");
        return ESP_ERR_INVALID_ARG;
    }

    cJSON_Delete(root);

    if (year < 2000 || year > 2099 ||
        month < 1 || month > 12 ||
        day < 1 || day > 31 ||
        hour < 0 || hour > 23 ||
        minute < 0 || minute > 59 ||
        second < 0 || second > 59 ||
        weekday_index < 0 || weekday_index > 6) {
        ESP_LOGW(TAG, "Datetime JSON value out of range");
        return ESP_ERR_INVALID_ARG;
    }

    datetime->year = (uint16_t)year;
    datetime->month = (uint8_t)month;
    datetime->day = (uint8_t)day;
    datetime->hour = (uint8_t)hour;
    datetime->minute = (uint8_t)minute;
    datetime->second = (uint8_t)second;
    datetime->weekday = (uint8_t)weekday_index;
    return ESP_OK;
}

