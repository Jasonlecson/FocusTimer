#include <stdio.h>
#include <sys/lock.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "esp_sleep.h"

#include "lvgl.h"
#include "ui.h"
#include "screens.h"
#include "ui_nav.h"

#include "spi_shared_lock.h"
#include "lvgl_user.h"
#include "sys_init.h"
#include "aw96103.h"
#include "lvgl_indev.h"
#include "stcc4.h"
#include "pcf85263a.h"
#include "imu.h"
#include "aw32001.h"
#include "battery.h"
#include "nvs_storage.h"
#include "power_management.h"
#include "st7305_2p9.h"
#include "sleep.h"
#include "pinmap.h"

#define TAG "main"

static void main_imu_rotation_cb(imu_rotation_t rotation, void *user_ctx)
{
    (void)user_ctx;
    lvgl_user_set_rotation(rotation == IMU_ROTATION_FLIPPED ? LV_DISPLAY_ROTATION_270
                                                            : LV_DISPLAY_ROTATION_90);
}

/* 面板 SPI 访问统一走共享锁，避免与 LVGL flush 并发访问 SPI 驱动导致挂死 */
static esp_err_t main_panel_set_power_mode(esp_lcd_panel_handle_t panel_handle, st7305_power_mode_t mode)
{
    if (!spi_shared_lock_take(portMAX_DELAY))
    {
        return ESP_ERR_TIMEOUT;
    }
    esp_err_t err = esp_lcd_panel_st7305_set_power_mode(panel_handle, mode);
    spi_shared_lock_give();
    return err;
}

static esp_err_t main_panel_disp_on_off(esp_lcd_panel_handle_t panel_handle, bool on)
{
    if (!spi_shared_lock_take(portMAX_DELAY))
    {
        return ESP_ERR_TIMEOUT;
    }
    esp_err_t err = esp_lcd_panel_disp_on_off(panel_handle, on);
    spi_shared_lock_give();
    return err;
}

void app_main(void)
{
    uint32_t wake_causes = esp_sleep_get_wakeup_causes();
    ESP_LOGI(TAG, "boot, wakeup causes=0x%08lx", wake_causes);

    ESP_ERROR_CHECK_WITHOUT_ABORT(sleep_init_nvs_flash());
    bool wakeup_from_timer = power_management_is_wakeup_from_timer();
    bool wakeup_by_touch = power_management_is_wakeup_by_touch();
    bool wakeup_by_rtc = power_management_is_wakeup_by_rtc();

    if (wakeup_from_timer)
    {
        sleep_handle_rtc_wakeup();
        return;
    }

    if (wakeup_by_rtc && !wakeup_by_touch)
    {
        sleep_handle_rtc_wakeup();
        return;
    }

    sys_init_core();
    sleep_sync_daily_record_on_midnight_wakeup();
    sys_init_devices();
    aw96103_register_key_event_cb(aw_touch_key_event_cb, NULL);
    sleep_register_pre_deepsleep_cb();
    imu_register_rotation_cb(main_imu_rotation_cb, NULL);
    lvgl_user_init(panel_handle, io_handle);
    power_management_register_panel(panel_handle);
    ESP_ERROR_CHECK_WITHOUT_ABORT(power_management_init());
    _lock_acquire(&lvgl_api_lock);
    ui_nav_init();
    lv_scr_load(objects.main);
    lvgl_indev_init();
    _lock_release(&lvgl_api_lock);
    sleep_register_ble_datetime_cb();
    sleep_register_ble_power_settings_cb();

    /* 如果是触摸唤醒，通常意味着用户要操作。
       由于 ext1 是电平唤醒，触摸那一下不一定会再产生一次下降沿中断，
       因此这里主动恢复屏幕到 HPM，避免"已唤醒但界面不刷新/无法操作"的假死观感。 */
    if (wakeup_by_touch)
    {
        power_management_notify_user_activity();
    }

    if (!wakeup_from_timer && !wakeup_by_touch)
    {
        (void)main_panel_set_power_mode(panel_handle, ST7305_PWR_MODE_HPM);
        /* 正常启动：显示启动画面 */
        _lock_acquire(&lvgl_api_lock);
        ui_screen_ensure(SCREEN_ID_START);
        lv_screen_load_anim(objects.start, LV_SCREEN_LOAD_ANIM_NONE, 0, 0, false);
        _lock_release(&lvgl_api_lock);
        ESP_ERROR_CHECK(main_panel_disp_on_off(panel_handle, true));
        vTaskDelay(pdMS_TO_TICKS(1000));
        _lock_acquire(&lvgl_api_lock);
        ui_nav_to(SCREEN_ID_MAIN, LV_SCREEN_LOAD_ANIM_OVER_BOTTOM, 150, true);
        _lock_release(&lvgl_api_lock);
    }
    ESP_ERROR_CHECK(main_panel_disp_on_off(panel_handle, true));

    imu_start_flip_detection_task();

    // 注册shipping mode回调并启动电源按键检测
    sleep_register_shipping_mode_cb();
    aw32001_power_key_init();
    vTaskDelay(pdMS_TO_TICKS(50));
    ESP_ERROR_CHECK(main_panel_disp_on_off(panel_handle, true));
}
