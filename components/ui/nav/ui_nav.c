#include "ui_nav.h"

#include "esp_log.h"
#include "lvgl_indev.h"

#define TAG "ui_nav"

/* 调试开关：临时打印界面创建/销毁时的 LVGL 内存池剩余量，验证后置 0 */
#define UI_NAV_DEBUG_LOG 0

typedef struct
{
    enum ScreensEnum id;
    lv_obj_t **root;
    void (*create)(void);
} screen_desc_t;

static const screen_desc_t s_screens[] = {
    {SCREEN_ID_START, &objects.start, create_screen_start},
    {SCREEN_ID_MAIN, &objects.main, create_screen_main},
    {SCREEN_ID_SUB_MAIN, &objects.sub_main, create_screen_sub_main},
    {SCREEN_ID_MP3, &objects.mp3, create_screen_mp3},
    {SCREEN_ID_TIME_SETTING, &objects.time_setting, create_screen_time_setting},
    {SCREEN_ID_POMODORO, &objects.pomodoro, create_screen_pomodoro},
    {SCREEN_ID_MESSAGE, &objects.message, create_screen_message},
    {SCREEN_ID_POWER_SETTING, &objects.power_setting, create_screen_power_setting},
    {SCREEN_ID_DATA_SYNC, &objects.data_sync, create_screen_data_sync},
    {SCREEN_ID_VOCABULARY, &objects.vocabulary, create_screen_vocabulary},
};

static const screen_desc_t *find_desc(enum ScreensEnum id)
{
    for (size_t i = 0; i < sizeof(s_screens) / sizeof(s_screens[0]); i++)
    {
        if (s_screens[i].id == id)
        {
            return &s_screens[i];
        }
    }
    return NULL;
}

/**
 * @brief 清除 objects 中属于指定界面的指针
 *
 * 与 screens.h 的 objects_t 字段一一对应；若 EEZ 重新生成 screens.c/h
 * 后控件字段有增减，需要同步维护这里。
 */
static void clear_screen_objects(enum ScreensEnum id)
{
    switch (id)
    {
        case SCREEN_ID_START:
            objects.start = NULL;
            break;
        case SCREEN_ID_MAIN:
            objects.main = NULL;
            objects.main_scr_goto_submain_btn = NULL;
            objects.main_scr_time_label = NULL;
            objects.main_scr_temp_value_label = NULL;
            objects.main_scr_humid_value_label = NULL;
            objects.main_scr_co2_value_label = NULL;
            objects.main_scr_month_label = NULL;
            objects.main_scr_date_value_label = NULL;
            objects.main_scr_dayofweek_value_label = NULL;
            objects.main_scr_battery_status_label = NULL;
            objects.main_scr_battery_capacity_label = NULL;
            break;
        case SCREEN_ID_SUB_MAIN:
            objects.sub_main = NULL;
            objects.submain_back_to_main_btn = NULL;
            objects.submain_scr_enter_pomodoro_btn = NULL;
            objects.submain_scr_enter_time_setting_btn = NULL;
            objects.submain_scr_enter_mp3_btn = NULL;
            objects.submain_scr_enter_power_setting_btn = NULL;
            objects.submain_scr_enter_power_setting_btn_1 = NULL;
            objects.submain_scr_enter_vocabulary_btn = NULL;
            objects.submain_version_label = NULL;
            break;
        case SCREEN_ID_MP3:
            objects.mp3 = NULL;
            objects.mp3_scr_back_to_main_btn = NULL;
            objects.mp3_scr_musictitle_label = NULL;
            objects.mp3_scr_play_progress = NULL;
            objects.mp3_scr_backward_btn = NULL;
            objects.mp3_scr_play_pause_btn = NULL;
            objects.mp3_scr_forward_btn = NULL;
            objects.mp3_scr_volume_slider = NULL;
            objects.mp3_scr_current_total_time_label = NULL;
            objects.mp3_scr_file_count_label = NULL;
            break;
        case SCREEN_ID_TIME_SETTING:
            objects.time_setting = NULL;
            objects.time_setting_scr_back_to_main_btn = NULL;
            objects.time_setting_scr_year_btn = NULL;
            objects.time_setting_scr_month_btn = NULL;
            objects.time_setting_scr_day_btn = NULL;
            objects.time_setting_scr_weekday_btn = NULL;
            objects.time_setting_scr_hour_btn = NULL;
            objects.time_setting_scr_minute_btn = NULL;
            break;
        case SCREEN_ID_POMODORO:
            objects.pomodoro = NULL;
            objects.pomodoro_back_to_main_btn = NULL;
            objects.pomodoro_scr_start_pause_btn = NULL;
            objects.pomodoro_scr_reset_btn = NULL;
            objects.pomodoro_scr_skip_btn = NULL;
            objects.pomodoro_scr_arc_progress = NULL;
            objects.pomodoro_scr_timer_label = NULL;
            objects.pomodoro_scr_working_status_label = NULL;
            objects.pomodoro_scr_nowtime_label = NULL;
            objects.pomodoro_scr_nap_cnt = NULL;
            objects.pomodoro_scr_focus_cnt = NULL;
            break;
        case SCREEN_ID_MESSAGE:
            objects.message = NULL;
            objects.message_scr_content_label = NULL;
            objects.message_scr_title_label = NULL;
            objects.message_scr_btn = NULL;
            break;
        case SCREEN_ID_POWER_SETTING:
            objects.power_setting = NULL;
            objects.power_setting_scr_back_to_main_btn = NULL;
            objects.power_setting_scr_lpm_checkbox = NULL;
            objects.power_setting_scr_auto_sleep_checkbox = NULL;
            objects.power_setting_scr_charge_limit_slider = NULL;
            objects.power_setting_scr_charge_limit_label = NULL;
            objects.power_setting_scr_start_hour_btn = NULL;
            objects.power_setting_scr_start_minute_btn = NULL;
            objects.power_setting_scr_end_hour_btn = NULL;
            objects.power_setting_scr_end_minute_btn = NULL;
            break;
        case SCREEN_ID_DATA_SYNC:
            objects.data_sync = NULL;
            objects.data_sync_back_to_main_btn = NULL;
            objects.data_sync_scr_ble_checkbox = NULL;
            objects.data_sync_scr_ble_status_label = NULL;
            break;
        case SCREEN_ID_VOCABULARY:
            objects.vocabulary = NULL;
            objects.vocabulary_back_to_main_btn = NULL;
            objects.vocabulary_scr_word_label = NULL;
            objects.vocabulary_scr_phonetic_label = NULL;
            objects.vocabulary_scr_meaning_label = NULL;
            objects.vocabulary_scr_example_label = NULL;
            objects.vocabulary_scr_progress_label = NULL;
            objects.vocabulary_scr_count_label = NULL;
            objects.vocabulary_scr_known_btn = NULL;
            objects.vocabulary_scr_unknown_btn = NULL;
            break;
        default:
            break;
    }
}

#if UI_NAV_DEBUG_LOG
static void log_lvgl_mem(const char *action, enum ScreensEnum id)
{
    lv_mem_monitor_t mon;
    lv_mem_monitor(&mon);
    ESP_LOGI(TAG, "%s screen %d: lvgl free=%u/%u max_used=%u",
             action, (int)id, (unsigned)mon.free_size, (unsigned)mon.total_size, (unsigned)mon.max_used);
}
#endif

static void screen_delete_cb(lv_event_t *e)
{
    lv_obj_t *scr = lv_event_get_target(e);
    enum ScreensEnum id = (enum ScreensEnum)(uintptr_t)lv_event_get_user_data(e);

    /* 屏幕对象销毁前移除输入层缓存，避免焦点列表残留悬空指针 */
    lvgl_indev_invalidate_screen(scr);
    clear_screen_objects(id);
#if UI_NAV_DEBUG_LOG
    log_lvgl_mem("deleted", id);
#endif
}

lv_obj_t *ui_screen_ensure(enum ScreensEnum screen_id)
{
    const screen_desc_t *desc = find_desc(screen_id);
    if (desc == NULL)
    {
        return NULL;
    }

    if (*(desc->root) != NULL)
    {
        return *(desc->root);
    }

    desc->create();
    lv_obj_t *scr = *(desc->root);
    if (scr != NULL)
    {
        /* 界面被 LVGL 自动删除（切屏动画结束）或手动删除时清理指针与缓存 */
        lv_obj_add_event_cb(scr, screen_delete_cb, LV_EVENT_DELETE, (void *)(uintptr_t)screen_id);
#if UI_NAV_DEBUG_LOG
        log_lvgl_mem("created", screen_id);
#endif
    }

    return scr;
}

void ui_nav_init(void)
{
    lv_display_t *dispp = lv_display_get_default();
    if (dispp != NULL)
    {
        /* 与 EEZ 生成的 create_screens() 保持一致的默认主题初始化 */
        lv_theme_t *theme = lv_theme_default_init(dispp,
                                                  lv_palette_main(LV_PALETTE_BLUE),
                                                  lv_palette_main(LV_PALETTE_RED),
                                                  false,
                                                  LV_FONT_DEFAULT);
        lv_display_set_theme(dispp, theme);
    }

    /* 主界面是常驻入口，其余界面按需创建 */
    (void)ui_screen_ensure(SCREEN_ID_MAIN);
}

void ui_nav_to(enum ScreensEnum screen_id, lv_screen_load_anim_t anim, uint32_t time_ms, bool release_old)
{
    lv_obj_t *target = ui_screen_ensure(screen_id);
    if (target == NULL)
    {
        return;
    }

    lv_obj_t *active = lv_screen_active();
    if (active == target)
    {
        return;
    }

    /* 主界面与弹窗屏幕不随切换删除 */
    if (active == objects.main || active == objects.message)
    {
        release_old = false;
    }

    lv_screen_load_anim(target, anim, time_ms, 0, release_old);
}
