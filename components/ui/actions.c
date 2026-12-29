#include "actions.h"
#include "ui.h"
#include "esp_lcd_panel_ops.h"
#include "st7305_2p9.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "screens.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_sleep.h"
#include "lvgl_user.h"
#include "lvgl_indev.h"
#include "stcc4.h"
#include "main_screen_calls.h"
#include "mp3_screen_calls.h"
#include "pomodoro_screen_calls.h"
#include "message_screen_calls.h"
#include "setting_screen_calls.h"
#include "power_setting_screen_calls.h"
#include "data_sync_screen_calls.h"
#include "vocabulary_screen_calls.h"
#include "game_zone.h"
#include "ui_nav.h"
#include "ebook_reader.h"

#include <stdint.h>

extern esp_lcd_panel_handle_t panel_handle;

static bool ui_action_blocked_by_message_modal(void)
{
    return message_screen_is_modal_active();
}

void action_goto_submain_btn(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED)
    {
        if (ui_action_blocked_by_message_modal())
        {
            return;
        }
        ui_nav_to(SCREEN_ID_SUB_MAIN, LV_SCREEN_LOAD_ANIM_OVER_LEFT, 150, false);
    }
}

void action_back_to_main_btn(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);

    if (code == LV_EVENT_SHORT_CLICKED)
    {
        if (ui_action_blocked_by_message_modal())
        {
            return;
        }
        /* 应用内返回键：回到二级菜单图标页；二级菜单自己的返回键才回时钟主界面 */
        if (lv_event_get_target(e) == objects.submain_back_to_main_btn)
        {
            ui_nav_to(SCREEN_ID_MAIN, LV_SCREEN_LOAD_ANIM_MOVE_RIGHT, 150, true);
        }
        else
        {
            ui_nav_to(SCREEN_ID_SUB_MAIN, LV_SCREEN_LOAD_ANIM_MOVE_RIGHT, 150, true);
        }
    }
}

void action_main_scr(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SCREEN_LOADED)
    {
        main_screen_start_update_task();
        main_screen_start_idle_detect();
    }
    if (code == LV_EVENT_SCREEN_UNLOADED)
    {
        main_screen_stop_update_task();
        main_screen_stop_idle_detect();
    }
}

void action_submain_scr_enter_pomodoro_btn(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED)
    {
        if (ui_action_blocked_by_message_modal())
        {
            return;
        }
        ui_nav_to(SCREEN_ID_POMODORO, LV_SCREEN_LOAD_ANIM_OVER_LEFT, 150, false);
    }
}

void action_submain_scr_enter_mp3_btn(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED)
    {
        if (ui_action_blocked_by_message_modal())
        {
            return;
        }
        ui_nav_to(SCREEN_ID_MP3, LV_SCREEN_LOAD_ANIM_OVER_LEFT, 150, false);
    }
}

void action_submain_scr_enter_time_setting_btn(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED)
    {
        if (ui_action_blocked_by_message_modal())
        {
            return;
        }
        ui_nav_to(SCREEN_ID_TIME_SETTING, LV_SCREEN_LOAD_ANIM_OVER_LEFT, 150, false);
    }
}

void action_pomodoro_scr_start_pause_btn(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED)
    {
        if (ui_action_blocked_by_message_modal())
        {
            return;
        }
        pomodoro_screen_toggle_pause();
    }
}

void action_pomodoro_scr_reset_btn(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED)
    {
        if (ui_action_blocked_by_message_modal())
        {
            return;
        }
        pomodoro_screen_reset();
    }
}

void action_pomodoro_scr_skip_btn(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED)
    {
        if (ui_action_blocked_by_message_modal())
        {
            return;
        }
        pomodoro_screen_skip();
    }
}

void action_pomodoro_scr(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SCREEN_LOAD_START)
    {
        pomodoro_screen_start_update_task();
    }
    if (code == LV_EVENT_SCREEN_UNLOAD_START)
    {
        pomodoro_screen_stop_update_task();
    }
}

void action_message_scr_btn(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED)
    {
        message_screen_handle_ok();
    }
}

void action_mp3_scr(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SCREEN_LOADED)
    {
        mp3_screen_start_update_task();
    }
    if (code == LV_EVENT_SCREEN_UNLOADED)
    {
        mp3_screen_stop_update_task();
        lvgl_indev_invalidate_screen(lv_event_get_target(e));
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
    }
}

void action_mp3_scr_backward_btn(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED)
    {
        if (ui_action_blocked_by_message_modal())
        {
            return;
        }
        mp3_screen_play_prev();
    }
}

void action_mp3_scr_play_pause_btn(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED)
    {
        if (ui_action_blocked_by_message_modal())
        {
            return;
        }
        mp3_screen_toggle_pause();
    }
}

void action_mp3_scr_forward_btn(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED)
    {
        if (ui_action_blocked_by_message_modal())
        {
            return;
        }
        mp3_screen_play_next();
    }
}

void action_mp3_scr_volume_slider(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_VALUE_CHANGED)
    {
        if (ui_action_blocked_by_message_modal())
        {
            return;
        }
        mp3_screen_set_volume_from_slider(lv_event_get_target(e));
    }
}

void action_time_setting_scr_date_btn(lv_event_t *e)
{
    handle_time_setting_date_btn_event(e);
}

void action_time_setting_scr(lv_event_t *e)
{
    handle_time_setting_screen_load_unload_event(e);
}

void action_submain_scr_enter_power_setting_btn(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED)
    {
        if (ui_action_blocked_by_message_modal())
        {
            return;
        }
        ui_nav_to(SCREEN_ID_POWER_SETTING, LV_SCREEN_LOAD_ANIM_OVER_LEFT, 150, false);
    }
}

void action_power_setting_scr_charge_limit_slider(lv_event_t *e)
{
    handle_power_setting_scr_charge_limit_slider_event(e);
}

void action_power_setting_scr(lv_event_t *e)
{
    handle_power_setting_scr_event(e);
}

void action_power_setting_scr_time_btn(lv_event_t *e)
{
    handle_power_setting_scr_time_btn_event(e);
}

void action_submain_scr_enter_data_sync_scr(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED)
    {
        if (ui_action_blocked_by_message_modal())
        {
            return;
        }
        ui_nav_to(SCREEN_ID_DATA_SYNC, LV_SCREEN_LOAD_ANIM_OVER_LEFT, 150, false);
    }
}

void action_data_sync_scr(lv_event_t *e)
{
    handle_data_sync_scr_event(e);
}

void action_submain_scr(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SCREEN_LOAD_START)
    {
        lv_label_set_text(objects.submain_version_label, "v" FOCUS_TIMER_VERSION);
    }
}

void action_submain_scr_enter_vocabulary_btn(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED)
    {
        if (ui_action_blocked_by_message_modal())
        {
            return;
        }
        ui_nav_to(SCREEN_ID_VOCABULARY, LV_SCREEN_LOAD_ANIM_OVER_LEFT, 150, false);
    }
}

void action_submain_scr_game_btn(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED)
    {
        if (ui_action_blocked_by_message_modal())
        {
            return;
        }
        int game_index = (int)(intptr_t)lv_event_get_user_data(e);
        game_zone_open(game_index);
    }
}

void action_submain_scr_enter_reader_btn(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED)
    {
        if (ui_action_blocked_by_message_modal())
        {
            return;
        }
        ebook_reader_open();
    }
}

void action_vocabulary_scr(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SCREEN_LOAD_START)
    {
        vocabulary_screen_start_session();
    }
    if (code == LV_EVENT_SCREEN_UNLOAD_START)
    {
        vocabulary_screen_stop_session();
    }
}

void action_vocabulary_scr_known_btn(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED)
    {
        if (ui_action_blocked_by_message_modal())
        {
            return;
        }
        vocabulary_answer_known();
    }
}

void action_vocabulary_scr_unknown_btn(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED)
    {
        if (ui_action_blocked_by_message_modal())
        {
            return;
        }
        vocabulary_answer_unknown();
    }
}

