#include "power_management.h"

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#include "esp_log.h"
#include "esp_check.h"
#include "esp_pm.h"
#include "esp_sleep.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_timer.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "st7305_2p9.h"
#include "spi_shared_lock.h"
#include "pinmap.h"
#include "pcf85263a.h"

#define TAG "power_mgmt"

/* ---- NVS 键名（唯一来源） ---- */
#define NVS_NAMESPACE "power_mgr"
#define NVS_KEY_AUTO_LPM "pm_auto_lpm"
#define NVS_KEY_AUTO_SLEEP "pm_auto_sleep"
#define NVS_KEY_CHG_THR "pm_chg_thr"
#define NVS_KEY_SLEEP_START_HOUR "pm_sleep_sh"
#define NVS_KEY_SLEEP_START_MINUTE "pm_sleep_sm"
#define NVS_KEY_SLEEP_END_HOUR "pm_sleep_eh"
#define NVS_KEY_SLEEP_END_MINUTE "pm_sleep_em"

/* ---- 空闲超时 ---- */
#define SCREEN_LPM_TIMEOUT_SEC (2)
#define DEEPSLEEP_IDLE_TIMEOUT_SEC (5 * 60)
#define DEFAULT_RTC_WAKEUP_MS (60 * 1000U)
#define SECONDS_PER_DAY (24U * 60U * 60U)

/* ---- 频率配置 ---- */
#define PM_MAX_FREQ_MHZ 96
#define PM_MIN_FREQ_MHZ 48

/* ---- 运行时状态 ---- */
static bool s_auto_lightsleep = POWER_MGMT_DEFAULT_AUTO_LPM;
static bool s_auto_sleep = POWER_MGMT_DEFAULT_AUTO_SLEEP;

static power_management_hook_cb_t s_pre_deepsleep_cb = NULL;
static void *s_pre_deepsleep_user_data = NULL;
static uint8_t s_charge_threshold = POWER_MGMT_DEFAULT_CHG_THRESHOLD;
static esp_lcd_panel_handle_t s_panel_handle = NULL;

static esp_timer_handle_t s_idle_timer = NULL;
static int32_t s_idle_seconds = 0;
static int32_t s_screen_idle_seconds = 0;
static bool s_screen_in_lpm = false;
static bool s_deepsleep_idle_detect_enabled = false;
static atomic_int s_deepsleep_prevent_count = 0;

static void set_screen_power_mode(st7305_power_mode_t power_mode)
{
    if (s_panel_handle == NULL)
        return;

    bool target_lpm = (power_mode == ST7305_PWR_MODE_LPM);
    if (s_screen_in_lpm == target_lpm)
        return;

    /* 面板 SPI 访问必须与 LVGL flush 串行化，否则并发访问 SPI 驱动会挂死 */
    if (!spi_shared_lock_take(portMAX_DELAY))
    {
        ESP_LOGW(TAG, "set screen power mode: take spi lock failed");
        return;
    }
    esp_err_t err = esp_lcd_panel_st7305_set_power_mode(s_panel_handle, power_mode);
    spi_shared_lock_give();
    if (err != ESP_OK)
    {
        ESP_LOGW(TAG, "set screen power mode %s failed: %s",
                 target_lpm ? "LPM" : "HPM", esp_err_to_name(err));
        return;
    }

    s_screen_in_lpm = target_lpm;
}

/* ==================== NVS 辅助 ==================== */

static uint8_t clamp_hour(uint8_t hour)
{
    return (hour <= 23U) ? hour : 0U;
}

static uint8_t clamp_minute(uint8_t minute)
{
    return (minute <= 59U) ? minute : 0U;
}

static uint8_t clamp_charge_threshold(uint8_t threshold)
{
    return (threshold > 100U) ? 100U : threshold;
}

static void sanitize_settings(power_management_settings_t *settings)
{
    if (settings == NULL)
    {
        return;
    }

    settings->charge_threshold = clamp_charge_threshold(settings->charge_threshold);
    settings->sleep_start_hour = clamp_hour(settings->sleep_start_hour);
    settings->sleep_start_minute = clamp_minute(settings->sleep_start_minute);
    settings->sleep_end_hour = clamp_hour(settings->sleep_end_hour);
    settings->sleep_end_minute = clamp_minute(settings->sleep_end_minute);
}

static esp_err_t nvs_read_u8_key(nvs_handle_t h, const char *key, uint8_t default_val, uint8_t *out)
{
    uint8_t val = default_val;
    esp_err_t err = nvs_get_u8(h, key, &val);
    if (err == ESP_ERR_NVS_NOT_FOUND)
    {
        *out = default_val;
        return ESP_OK;
    }
    if (err != ESP_OK)
    {
        *out = default_val;
        return err;
    }
    *out = val;
    return ESP_OK;
}

void power_management_get_default_settings(power_management_settings_t *out)
{
    if (out == NULL)
    {
        return;
    }

    out->auto_lightsleep = POWER_MGMT_DEFAULT_AUTO_LPM;
    out->auto_sleep = POWER_MGMT_DEFAULT_AUTO_SLEEP;
    out->charge_threshold = POWER_MGMT_DEFAULT_CHG_THRESHOLD;
    out->sleep_start_hour = POWER_MGMT_DEFAULT_SLEEP_START_HOUR;
    out->sleep_start_minute = POWER_MGMT_DEFAULT_SLEEP_START_MINUTE;
    out->sleep_end_hour = POWER_MGMT_DEFAULT_SLEEP_END_HOUR;
    out->sleep_end_minute = POWER_MGMT_DEFAULT_SLEEP_END_MINUTE;
}

esp_err_t power_management_load_settings(power_management_settings_t *out)
{
    if (out == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    power_management_get_default_settings(out);

    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &h);
    if (err == ESP_ERR_NVS_NOT_FOUND)
    {
        return ESP_OK; /* first boot: defaults */
    }
    if (err != ESP_OK)
    {
        ESP_LOGW(TAG, "open power_mgr nvs failed: %s", esp_err_to_name(err));
        return ESP_OK; /* keep defaults */
    }

    uint8_t auto_lpm = out->auto_lightsleep ? 1U : 0U;
    uint8_t auto_sleep = out->auto_sleep ? 1U : 0U;

    (void)nvs_read_u8_key(h, NVS_KEY_AUTO_LPM, auto_lpm, &auto_lpm);
    (void)nvs_read_u8_key(h, NVS_KEY_AUTO_SLEEP, auto_sleep, &auto_sleep);
    (void)nvs_read_u8_key(h, NVS_KEY_CHG_THR, out->charge_threshold, &out->charge_threshold);
    (void)nvs_read_u8_key(h, NVS_KEY_SLEEP_START_HOUR, out->sleep_start_hour, &out->sleep_start_hour);
    (void)nvs_read_u8_key(h, NVS_KEY_SLEEP_START_MINUTE, out->sleep_start_minute, &out->sleep_start_minute);
    (void)nvs_read_u8_key(h, NVS_KEY_SLEEP_END_HOUR, out->sleep_end_hour, &out->sleep_end_hour);
    (void)nvs_read_u8_key(h, NVS_KEY_SLEEP_END_MINUTE, out->sleep_end_minute, &out->sleep_end_minute);
    nvs_close(h);

    out->auto_lightsleep = (auto_lpm != 0U);
    out->auto_sleep = (auto_sleep != 0U);
    sanitize_settings(out);
    return ESP_OK;
}

esp_err_t power_management_load_sleep_period(power_management_sleep_period_t *period)
{
    if (period == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    power_management_settings_t settings;
    esp_err_t err = power_management_load_settings(&settings);
    if (err != ESP_OK)
    {
        return err;
    }

    period->start_hour = settings.sleep_start_hour;
    period->start_minute = settings.sleep_start_minute;
    period->end_hour = settings.sleep_end_hour;
    period->end_minute = settings.sleep_end_minute;
    return ESP_OK;
}

bool power_management_sleep_period_remaining_ms(const power_management_sleep_period_t *period,
                                                uint8_t hour,
                                                uint8_t minute,
                                                uint8_t second,
                                                uint32_t *out_remaining_ms)
{
    if (period == NULL || out_remaining_ms == NULL)
    {
        return false;
    }

    hour = clamp_hour(hour);
    minute = clamp_minute(minute);
    if (second > 59U)
    {
        second = 0U;
    }

    uint32_t start_seconds = ((uint32_t)period->start_hour * 60U + (uint32_t)period->start_minute) * 60U;
    uint32_t end_seconds = ((uint32_t)period->end_hour * 60U + (uint32_t)period->end_minute) * 60U;
    uint32_t now_seconds = ((uint32_t)hour * 60U + (uint32_t)minute) * 60U + (uint32_t)second;
    uint32_t remaining_seconds = 0;

    if (start_seconds == end_seconds)
    {
        return false; /* start==end means disabled */
    }

    if (start_seconds < end_seconds)
    {
        /* same-day window, e.g. 06:00~22:00 */
        if (now_seconds < start_seconds || now_seconds >= end_seconds)
        {
            return false;
        }
        remaining_seconds = end_seconds - now_seconds;
    }
    else
    {
        /* overnight window, e.g. 22:00~06:00 */
        if (now_seconds >= start_seconds)
        {
            remaining_seconds = (SECONDS_PER_DAY - now_seconds) + end_seconds;
        }
        else if (now_seconds < end_seconds)
        {
            remaining_seconds = end_seconds - now_seconds;
        }
        else
        {
            return false;
        }
    }

    if (remaining_seconds == 0U)
    {
        return false;
    }

    *out_remaining_ms = remaining_seconds * 1000U;
    return true;
}

/* ==================== 低功耗模式 ==================== */

static esp_err_t apply_auto_lightsleep(bool enable)
{
    if (enable)
    {
        esp_pm_config_t pm_config = {
            .max_freq_mhz = PM_MAX_FREQ_MHZ,
            .min_freq_mhz = PM_MIN_FREQ_MHZ,
            .light_sleep_enable = true,
        };
        esp_err_t err = esp_pm_configure(&pm_config);
        if (err != ESP_OK)
        {
            ESP_LOGE(TAG, "esp_pm_configure enable failed: %s", esp_err_to_name(err));
        }
        else
        {
            ESP_LOGI(TAG, "auto light sleep enabled (%d/%d MHz)", PM_MAX_FREQ_MHZ, PM_MIN_FREQ_MHZ);
        }
        return err;
    }

    esp_pm_config_t pm_config = {
        .max_freq_mhz = PM_MAX_FREQ_MHZ,
        .min_freq_mhz = PM_MAX_FREQ_MHZ,
        .light_sleep_enable = false,
    };
    esp_err_t err = esp_pm_configure(&pm_config);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "esp_pm_configure disable failed: %s", esp_err_to_name(err));
    }
    else
    {
        ESP_LOGI(TAG, "auto light sleep disabled");
    }
    return err;
}

static void apply_settings_runtime(const power_management_settings_t *settings)
{
    s_auto_lightsleep = settings->auto_lightsleep;
    s_auto_sleep = settings->auto_sleep;
    s_charge_threshold = settings->charge_threshold;

    if (!s_auto_sleep)
    {
        s_idle_seconds = 0;
    }

    (void)apply_auto_lightsleep(s_auto_lightsleep);
}

esp_err_t power_management_save_settings(const power_management_settings_t *settings)
{
    if (settings == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    power_management_settings_t sanitized = *settings;
    sanitize_settings(&sanitized);

    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "open power_mgr nvs for write failed: %s", esp_err_to_name(err));
        return err;
    }

    err = nvs_set_u8(h, NVS_KEY_AUTO_LPM, sanitized.auto_lightsleep ? 1U : 0U);
    if (err == ESP_OK)
    {
        err = nvs_set_u8(h, NVS_KEY_AUTO_SLEEP, sanitized.auto_sleep ? 1U : 0U);
    }
    if (err == ESP_OK)
    {
        err = nvs_set_u8(h, NVS_KEY_CHG_THR, sanitized.charge_threshold);
    }
    if (err == ESP_OK)
    {
        err = nvs_set_u8(h, NVS_KEY_SLEEP_START_HOUR, sanitized.sleep_start_hour);
    }
    if (err == ESP_OK)
    {
        err = nvs_set_u8(h, NVS_KEY_SLEEP_START_MINUTE, sanitized.sleep_start_minute);
    }
    if (err == ESP_OK)
    {
        err = nvs_set_u8(h, NVS_KEY_SLEEP_END_HOUR, sanitized.sleep_end_hour);
    }
    if (err == ESP_OK)
    {
        err = nvs_set_u8(h, NVS_KEY_SLEEP_END_MINUTE, sanitized.sleep_end_minute);
    }
    if (err == ESP_OK)
    {
        err = nvs_commit(h);
    }
    nvs_close(h);

    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "save power settings failed: %s", esp_err_to_name(err));
        return err;
    }

    apply_settings_runtime(&sanitized);

    ESP_LOGI(TAG,
             "settings saved: auto_lpm=%d auto_sleep=%d chg=%u%% sleep=%02u:%02u-%02u:%02u",
             sanitized.auto_lightsleep,
             sanitized.auto_sleep,
             sanitized.charge_threshold,
             sanitized.sleep_start_hour,
             sanitized.sleep_start_minute,
             sanitized.sleep_end_hour,
             sanitized.sleep_end_minute);
    return ESP_OK;
}

static esp_err_t nvs_write_u8_key(const char *key, uint8_t val)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h);
    if (err != ESP_OK)
    {
        return err;
    }
    err = nvs_set_u8(h, key, val);
    if (err == ESP_OK)
    {
        err = nvs_commit(h);
    }
    nvs_close(h);
    return err;
}

esp_err_t power_management_set_auto_lightsleep(bool enable)
{
    s_auto_lightsleep = enable;
    esp_err_t err = nvs_write_u8_key(NVS_KEY_AUTO_LPM, enable ? 1U : 0U);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "persist auto_lpm failed: %s", esp_err_to_name(err));
    }
    esp_err_t apply_err = apply_auto_lightsleep(enable);
    return (err != ESP_OK) ? err : apply_err;
}

bool power_management_get_auto_lightsleep(void)
{
    return s_auto_lightsleep;
}

void power_management_register_panel(esp_lcd_panel_handle_t panel)
{
    s_panel_handle = panel;
    s_screen_in_lpm = false;
}

void power_management_notify_user_activity(void)
{
    set_screen_power_mode(ST7305_PWR_MODE_HPM);

    power_management_reset_idle_timer();
}

/* ==================== 自动休眠 ==================== */

esp_err_t power_management_set_auto_sleep(bool enable)
{
    s_auto_sleep = enable;
    if (!enable)
    {
        s_idle_seconds = 0;
    }
    esp_err_t err = nvs_write_u8_key(NVS_KEY_AUTO_SLEEP, enable ? 1U : 0U);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "persist auto_sleep failed: %s", esp_err_to_name(err));
    }
    else
    {
        ESP_LOGI(TAG, "auto sleep %s", enable ? "enabled" : "disabled");
    }
    return err;
}

bool power_management_get_auto_sleep(void)
{
    return s_auto_sleep;
}

/* ==================== 充电阈值 ==================== */

esp_err_t power_management_set_charge_threshold(uint8_t threshold)
{
    s_charge_threshold = clamp_charge_threshold(threshold);
    esp_err_t err = nvs_write_u8_key(NVS_KEY_CHG_THR, s_charge_threshold);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "persist charge threshold failed: %s", esp_err_to_name(err));
    }
    else
    {
        ESP_LOGI(TAG, "charge threshold set to %d%%", s_charge_threshold);
    }
    return err;
}

uint8_t power_management_get_charge_threshold(void)
{
    return s_charge_threshold;
}

/* ==================== 空闲检测定时器 ==================== */

static void idle_timer_cb(void *arg)
{
    (void)arg;

    s_screen_idle_seconds++;
    if (s_screen_idle_seconds >= SCREEN_LPM_TIMEOUT_SEC)
    {
        set_screen_power_mode(ST7305_PWR_MODE_LPM);
    }

    if (!s_auto_sleep || !s_deepsleep_idle_detect_enabled)
        return;

    /* 有组件阻止自动深度睡眠（如 MP3 播放中） */
    if (atomic_load(&s_deepsleep_prevent_count) > 0)
    {
        s_idle_seconds = 0;
        return;
    }

    s_idle_seconds++;
    if (s_idle_seconds >= DEEPSLEEP_IDLE_TIMEOUT_SEC)
    {
        ESP_LOGI(TAG, "idle timeout %ds, entering deep sleep", DEEPSLEEP_IDLE_TIMEOUT_SEC);
        power_management_enter_deepsleep(300 * 1000);
    }
}

void power_management_reset_idle_timer(void)
{
    s_idle_seconds = 0;
    s_screen_idle_seconds = 0;
}

void power_management_start_idle_timer(void)
{
    if (s_idle_timer == NULL)
    {
        const esp_timer_create_args_t timer_args = {
            .callback = idle_timer_cb,
            .name = "idle_timer",
            .arg = NULL,
            .skip_unhandled_events = true,
        };
        esp_err_t err = esp_timer_create(&timer_args, &s_idle_timer);
        if (err != ESP_OK)
        {
            ESP_LOGE(TAG, "create idle timer failed: %s", esp_err_to_name(err));
            return;
        }
    }
    power_management_reset_idle_timer();
    esp_err_t err = esp_timer_is_active(s_idle_timer) ? esp_timer_restart(s_idle_timer, 1000000) : esp_timer_start_periodic(s_idle_timer, 1000000);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "start idle timer failed: %s", esp_err_to_name(err));
        return;
    }
    ESP_LOGD(TAG, "idle timer started");
}

void power_management_stop_idle_timer(void)
{
    if (s_idle_timer != NULL)
    {
        esp_timer_stop(s_idle_timer);
        ESP_LOGD(TAG, "idle timer stopped");
    }
    power_management_reset_idle_timer();
}

void power_management_start_deepsleep_idle_detect(void)
{
    s_deepsleep_idle_detect_enabled = true;
    s_idle_seconds = 0;
}

void power_management_stop_deepsleep_idle_detect(void)
{
    s_deepsleep_idle_detect_enabled = false;
    s_idle_seconds = 0;
}

void power_management_prevent_auto_deepsleep(void)
{
    int count = atomic_fetch_add(&s_deepsleep_prevent_count, 1) + 1;
    ESP_LOGD(TAG, "prevent auto deepsleep, count=%d", count);
}

void power_management_allow_auto_deepsleep(void)
{
    int prev = atomic_load(&s_deepsleep_prevent_count);
    while (prev > 0)
    {
        if (atomic_compare_exchange_weak(&s_deepsleep_prevent_count, &prev, prev - 1))
        {
            break;
        }
    }
    ESP_LOGD(TAG, "allow auto deepsleep, count=%d", atomic_load(&s_deepsleep_prevent_count));
}

/* ==================== Deep Sleep / Wakeup ==================== */

bool power_management_is_wakeup_from_sleep(void)
{
    uint32_t causes = esp_sleep_get_wakeup_causes();
    return (causes & (1UL << ESP_SLEEP_WAKEUP_TIMER)) || (causes & (1UL << ESP_SLEEP_WAKEUP_EXT1));
}

bool power_management_is_wakeup_from_timer(void)
{
    return esp_sleep_get_wakeup_causes() & (1UL << ESP_SLEEP_WAKEUP_TIMER);
}

bool power_management_is_wakeup_by_touch(void)
{
    uint32_t causes = esp_sleep_get_wakeup_causes();
    if (!(causes & (1UL << ESP_SLEEP_WAKEUP_EXT1)))
    {
        return false;
    }

    return (esp_sleep_get_ext1_wakeup_status() & BIT(TOUCH_INT_PIN)) != 0;
}

bool power_management_is_wakeup_by_rtc(void)
{
    uint32_t causes = esp_sleep_get_wakeup_causes();
    if (!(causes & (1UL << ESP_SLEEP_WAKEUP_EXT1)))
    {
        return false;
    }

    return (esp_sleep_get_ext1_wakeup_status() & BIT(RTC_INT_PIN)) != 0;
}

esp_err_t power_management_register_pre_deepsleep_cb(power_management_hook_cb_t cb, void *user_data)
{
    s_pre_deepsleep_cb = cb;
    s_pre_deepsleep_user_data = user_data;
    return ESP_OK;
}

static esp_err_t configure_rtc_periodic_wakeup(void)
{
    pcf85263a_handle_t rtc_handle = pcf85263a_get_handle();
    if (rtc_handle == NULL)
    {
        return ESP_ERR_INVALID_STATE;
    }

    ESP_RETURN_ON_ERROR(pcf85263a_set_inta_mode(rtc_handle, PCF85263A_INTA_MODE_INTERRUPT),
                        TAG,
                        "set RTC INTA interrupt mode failed");
    ESP_RETURN_ON_ERROR(pcf85263a_set_inta_mask(rtc_handle, PCF85263A_INTA_ILP, true),
                        TAG,
                        "set RTC INTA level interrupt mode failed");
    ESP_RETURN_ON_ERROR(pcf85263a_enable_alarm1_interrupt(rtc_handle, false),
                        TAG,
                        "disable RTC alarm1 interrupt failed");
    ESP_RETURN_ON_ERROR(pcf85263a_clear_flags(rtc_handle, PCF85263A_FLAG_PIF | PCF85263A_FLAG_A1F),
                        TAG,
                        "clear RTC flags failed");
    ESP_RETURN_ON_ERROR(pcf85263a_set_periodic_interrupt(rtc_handle, PCF85263A_PERIODIC_EVERY_MINUTE),
                        TAG,
                        "set RTC periodic wakeup failed");

    return ESP_OK;
}

static esp_err_t configure_rtc_alarm_wakeup(uint8_t hour, uint8_t minute)
{
    pcf85263a_handle_t rtc_handle = pcf85263a_get_handle();
    if (rtc_handle == NULL)
    {
        return ESP_ERR_INVALID_STATE;
    }

    pcf85263a_datetime_t now = {0};
    esp_err_t err = pcf85263a_get_datetime(rtc_handle, &now);
    if (err != ESP_OK)
    {
        return err;
    }

    pcf85263a_alarm1_t alarm = {
        .second = 0,
        .minute = minute,
        .hour = hour,
        .day = now.day,
        .month = now.month,
        .match_second = true,
        .match_minute = true,
        .match_hour = true,
        .match_day = false,
        .match_month = false,
    };

    ESP_RETURN_ON_ERROR(pcf85263a_set_inta_mode(rtc_handle, PCF85263A_INTA_MODE_INTERRUPT),
                        TAG,
                        "set RTC INTA interrupt mode failed");
    ESP_RETURN_ON_ERROR(pcf85263a_set_inta_mask(rtc_handle, PCF85263A_INTA_ILP, true),
                        TAG,
                        "set RTC INTA level interrupt mode failed");
    ESP_RETURN_ON_ERROR(pcf85263a_set_periodic_interrupt(rtc_handle, PCF85263A_PERIODIC_DISABLED),
                        TAG,
                        "disable RTC periodic wakeup failed");
    ESP_RETURN_ON_ERROR(pcf85263a_set_alarm1(rtc_handle, &alarm),
                        TAG,
                        "set RTC alarm1 wakeup failed");
    ESP_RETURN_ON_ERROR(pcf85263a_clear_flags(rtc_handle, PCF85263A_FLAG_PIF | PCF85263A_FLAG_A1F),
                        TAG,
                        "clear RTC flags failed");
    ESP_RETURN_ON_ERROR(pcf85263a_enable_alarm1_interrupt(rtc_handle, true),
                        TAG,
                        "enable RTC alarm1 interrupt failed");

    ESP_LOGI(TAG, "RTC alarm wakeup configured at %02u:%02u:00", hour, minute);
    return ESP_OK;
}

static void enter_deepsleep_with_ext1_wakeup(const char *rtc_mode_desc)
{
    /* 清掉上一轮 deep sleep 遗留的唤醒源配置/状态，避免下一次入睡时误复用旧 timer。 */
    esp_err_t err = esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    if (err != ESP_OK)
    {
        ESP_LOGW(TAG, "disable previous wakeup sources failed: %s", esp_err_to_name(err));
    }

    uint64_t wakeup_mask = BIT(TOUCH_INT_PIN) | BIT(RTC_INT_PIN);
    err = esp_sleep_enable_ext1_wakeup(wakeup_mask, ESP_EXT1_WAKEUP_ANY_LOW);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "enable ext1 wakeup failed (GPIO%d/GPIO%d): %s",
                 TOUCH_INT_PIN, RTC_INT_PIN, esp_err_to_name(err));
    }

    ESP_LOGI(TAG, "entering deep sleep, wakeup: RTC %s on GPIO%d low + touch GPIO%d low",
             rtc_mode_desc, RTC_INT_PIN, TOUCH_INT_PIN);
    esp_deep_sleep_start();
}

void power_management_enter_deepsleep(uint32_t wakeup_time_ms)
{
    if (wakeup_time_ms != DEFAULT_RTC_WAKEUP_MS)
    {
        ESP_LOGD(TAG, "timer wakeup request %lu ms is mapped to RTC every-minute wakeup",
                 (unsigned long)wakeup_time_ms);
    }

    /* 停止空闲计时器，避免 deep sleep 期间触发 */
    power_management_stop_idle_timer();
    s_deepsleep_idle_detect_enabled = false;

    /* 外设准备：允许在 deep sleep 前关断耗电外设 */
    if (s_pre_deepsleep_cb != NULL)
    {
        s_pre_deepsleep_cb(s_pre_deepsleep_user_data);
    }

    esp_err_t err = configure_rtc_periodic_wakeup();
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "configure RTC periodic wakeup failed: %s", esp_err_to_name(err));
    }

    enter_deepsleep_with_ext1_wakeup("every minute");
    /* 不会执行到这里 */
}

void power_management_enter_deepsleep_until_rtc_time(uint8_t hour, uint8_t minute)
{
    hour = clamp_hour(hour);
    minute = clamp_minute(minute);

    power_management_stop_idle_timer();
    s_deepsleep_idle_detect_enabled = false;

    if (s_pre_deepsleep_cb != NULL)
    {
        s_pre_deepsleep_cb(s_pre_deepsleep_user_data);
    }

    esp_err_t err = configure_rtc_alarm_wakeup(hour, minute);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "configure RTC alarm wakeup failed: %s", esp_err_to_name(err));
    }

    enter_deepsleep_with_ext1_wakeup("alarm");
    /* 不会执行到这里 */
}

/* ==================== 初始化 ==================== */

esp_err_t power_management_init(void)
{
    power_management_settings_t settings;
    (void)power_management_load_settings(&settings);

    s_auto_lightsleep = settings.auto_lightsleep;
    s_auto_sleep = settings.auto_sleep;
    s_charge_threshold = settings.charge_threshold;

    ESP_LOGI(TAG, "config from NVS: auto_lpm=%d, auto_sleep=%d, chg_thr=%d%%, sleep=%02u:%02u-%02u:%02u",
             s_auto_lightsleep,
             s_auto_sleep,
             s_charge_threshold,
             settings.sleep_start_hour,
             settings.sleep_start_minute,
             settings.sleep_end_hour,
             settings.sleep_end_minute);

    if (s_auto_lightsleep)
    {
        apply_auto_lightsleep(true);
    }

    s_deepsleep_idle_detect_enabled = false;
    atomic_store(&s_deepsleep_prevent_count, 0);

    power_management_start_idle_timer();
    return ESP_OK;
}
