#pragma once

#include "esp_err.h"

/**
 * @brief 供 sleep / BLE 回调使用的 UI 入口
 *
 * 这些函数内部自行获取 lvgl_api_lock，调用方不要再加锁。
 */
void ui_show_shutdown_message(void);
void ui_on_ble_datetime_updated(void);
void ui_on_ble_power_settings_updated(void);
void ui_prepare_rtc_wakeup_screen(void);
void ui_refresh_rtc_wakeup_screen(void);
esp_err_t ui_start_rtc_wakeup_sensors(void);
void ui_run_rtc_wakeup_refresh(void);
