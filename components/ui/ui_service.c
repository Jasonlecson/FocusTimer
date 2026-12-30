#include "ui_service.h"

#include <sys/lock.h>

#include "lvgl.h"
#include "lvgl_user.h"
#include "main_screen_calls.h"
#include "message_screen_calls.h"
#include "power_setting_screen_calls.h"
#include "screens.h"
#include "ui_nav.h"

void ui_show_shutdown_message(void)
{
    _lock_acquire(&lvgl_api_lock);
    message_screen_show_with_text("", "关机中...\n如果正在充电,拔下电源后才会关机", "OK");
    _lock_release(&lvgl_api_lock);
}

void ui_on_ble_datetime_updated(void)
{
    update_main_screen_date_labels(true);
}

void ui_on_ble_power_settings_updated(void)
{
    _lock_acquire(&lvgl_api_lock);
    power_setting_screen_reload_from_storage();
    _lock_release(&lvgl_api_lock);
}

void ui_prepare_rtc_wakeup_screen(void)
{
    _lock_acquire(&lvgl_api_lock);
    ui_nav_init();
    lv_scr_load(objects.main);
    if (lvgl_display != NULL)
    {
        lv_refr_now(lvgl_display);
    }
    _lock_release(&lvgl_api_lock);
}

void ui_refresh_rtc_wakeup_screen(void)
{
    _lock_acquire(&lvgl_api_lock);
    if (lvgl_display != NULL)
    {
        lv_refr_now(lvgl_display);
    }
    _lock_release(&lvgl_api_lock);
}

esp_err_t ui_start_rtc_wakeup_sensors(void)
{
    return main_screen_start_sensor_refresh();
}

void ui_run_rtc_wakeup_refresh(void)
{
    main_screen_set_auto_wakeup_refreshing(true);
    (void)main_screen_refresh_once_pending(1200);
    main_screen_set_auto_wakeup_refreshing(false);
}
