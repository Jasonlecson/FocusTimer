#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

struct esp_lcd_panel_t;
typedef struct esp_lcd_panel_t *esp_lcd_panel_handle_t;

#ifdef __cplusplus
extern "C"
{
#endif

/** Default values for power management NVS settings */
#define POWER_MGMT_DEFAULT_AUTO_LPM false
#define POWER_MGMT_DEFAULT_AUTO_SLEEP false
#define POWER_MGMT_DEFAULT_CHG_THRESHOLD 90
#define POWER_MGMT_DEFAULT_SLEEP_START_HOUR 22
#define POWER_MGMT_DEFAULT_SLEEP_START_MINUTE 0
#define POWER_MGMT_DEFAULT_SLEEP_END_HOUR 6
#define POWER_MGMT_DEFAULT_SLEEP_END_MINUTE 0

/**
 * @brief Full power-management settings snapshot (NVS-backed)
 *
 * Single source of truth for keys shared by UI / BLE / sleep paths.
 */
typedef struct
{
    bool auto_lightsleep;
    bool auto_sleep;
    uint8_t charge_threshold;
    uint8_t sleep_start_hour;
    uint8_t sleep_start_minute;
    uint8_t sleep_end_hour;
    uint8_t sleep_end_minute;
} power_management_settings_t;

/**
 * @brief Sleep-period window only (subset of full settings)
 */
typedef struct
{
    uint8_t start_hour;
    uint8_t start_minute;
    uint8_t end_hour;
    uint8_t end_minute;
} power_management_sleep_period_t;

/**
 * @brief 初始化电源管理模块
 *
 * - 从 NVS 读取持久化配置（低功耗模式、自动休眠、充电阈值、休眠时段）
 * - 若 NVS 无记录则使用默认值
 * - 若低功耗模式已启用，则立即调用 esp_pm_configure
 * - 启动全局屏幕空闲检测，自动在无按键时切换屏幕到 LPM
 */
esp_err_t power_management_init(void);

/**
 * @brief Fill settings with compile-time defaults
 */
void power_management_get_default_settings(power_management_settings_t *out);

/**
 * @brief Load all power settings from NVS (missing keys use defaults)
 */
esp_err_t power_management_load_settings(power_management_settings_t *out);

/**
 * @brief Persist all power settings to NVS and apply runtime side-effects
 *
 * Updates light-sleep policy, cached getters, and sleep-period fields.
 */
esp_err_t power_management_save_settings(const power_management_settings_t *settings);

/**
 * @brief Load only the configured sleep period from NVS
 */
esp_err_t power_management_load_sleep_period(power_management_sleep_period_t *period);

/**
 * @brief Pure helper: remaining ms inside the configured sleep window
 *
 * @return true if now is inside the period and *out_remaining_ms is set;
 *         false if disabled (start==end) or outside the window.
 */
bool power_management_sleep_period_remaining_ms(const power_management_sleep_period_t *period,
                                                uint8_t hour,
                                                uint8_t minute,
                                                uint8_t second,
                                                uint32_t *out_remaining_ms);

/* ---- 低功耗模式（auto light sleep）---- */

esp_err_t power_management_set_auto_lightsleep(bool enable);
bool power_management_get_auto_lightsleep(void);

/**
 * @brief 注册用于屏幕功耗切换的 LCD panel 句柄
 */
void power_management_register_panel(esp_lcd_panel_handle_t panel);

/**
 * @brief 记录一次用户活动；必要时会先将屏幕切回高功耗模式
 */
void power_management_notify_user_activity(void);

/* ---- 自动休眠 ---- */

esp_err_t power_management_set_auto_sleep(bool enable);
bool power_management_get_auto_sleep(void);

/* ---- 充电阈值 ---- */

esp_err_t power_management_set_charge_threshold(uint8_t threshold);
uint8_t power_management_get_charge_threshold(void);

/* ---- 空闲计时器 ---- */

/**
 * @brief 重置空闲计时器（用户有操作时调用）
 */
void power_management_reset_idle_timer(void);

/**
 * @brief 启动全局空闲检测定时器（开机调用）
 */
void power_management_start_idle_timer(void);

/**
 * @brief 停止全局空闲检测定时器
 */
void power_management_stop_idle_timer(void);

/**
 * @brief 启动仅 main 屏幕生效的 deep sleep 空闲检测
 */
void power_management_start_deepsleep_idle_detect(void);

/**
 * @brief 停止仅 main 屏幕生效的 deep sleep 空闲检测
 */
void power_management_stop_deepsleep_idle_detect(void);

/**
 * @brief 阻止自动深度睡眠（引用计数方式，可嵌套调用）
 *
 * 用于 MP3 播放等场景：播放开始时调用，播放结束时调用 allow。
 * 手动调用 power_management_enter_deepsleep() 不受此限制。
 */
void power_management_prevent_auto_deepsleep(void);

/**
 * @brief 取消阻止自动深度睡眠（与 prevent 配对使用）
 */
void power_management_allow_auto_deepsleep(void);

/* ---- Deep sleep hooks ---- */

typedef void (*power_management_hook_cb_t)(void *user_data);

/**
 * @brief 注册 deep sleep 前回调
 *
 * 在 power_management_enter_deepsleep() 内、调用 esp_deep_sleep_start() 前触发。
 * 典型用途：外设（如 IMU）在 deep sleep 前关断以降低静态功耗。
 */
esp_err_t power_management_register_pre_deepsleep_cb(power_management_hook_cb_t cb, void *user_data);

/* ---- Deep sleep / Wakeup ---- */

/**
 * @brief 是否从 deep sleep 唤醒（timer 或 ext1 wakeup）
 */
bool power_management_is_wakeup_from_sleep(void);

/**
 * @brief 是否因触摸操作从 deep sleep 唤醒
 */
bool power_management_is_wakeup_by_touch(void);
bool power_management_is_wakeup_by_rtc(void);
bool power_management_is_wakeup_from_timer(void);

/**
 * @brief 主动进入 deep sleep（RTC 每分钟中断唤醒 + 触摸中断唤醒）
 */
void power_management_enter_deepsleep(uint32_t wakeup_time_ms);

/**
 * @brief 主动进入 deep sleep（RTC Alarm1 在指定时间唤醒 + 触摸中断唤醒）
 */
void power_management_enter_deepsleep_until_rtc_time(uint8_t hour, uint8_t minute);

#ifdef __cplusplus
}
#endif
