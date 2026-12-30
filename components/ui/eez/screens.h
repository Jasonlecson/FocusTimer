#ifndef EEZ_LVGL_UI_SCREENS_H
#define EEZ_LVGL_UI_SCREENS_H

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

// Screens

enum ScreensEnum {
    _SCREEN_ID_FIRST = 1,
    SCREEN_ID_START = 1,
    SCREEN_ID_MAIN = 2,
    SCREEN_ID_SUB_MAIN = 3,
    SCREEN_ID_MP3 = 4,
    SCREEN_ID_TIME_SETTING = 5,
    SCREEN_ID_POMODORO = 6,
    SCREEN_ID_MESSAGE = 7,
    SCREEN_ID_POWER_SETTING = 8,
    SCREEN_ID_DATA_SYNC = 9,
    SCREEN_ID_VOCABULARY = 10,
    _SCREEN_ID_LAST = 10
};

typedef struct _objects_t {
    lv_obj_t *start;
    lv_obj_t *main;
    lv_obj_t *sub_main;
    lv_obj_t *mp3;
    lv_obj_t *time_setting;
    lv_obj_t *pomodoro;
    lv_obj_t *message;
    lv_obj_t *power_setting;
    lv_obj_t *data_sync;
    lv_obj_t *main_scr_goto_submain_btn;
    lv_obj_t *main_scr_time_label;
    lv_obj_t *main_scr_temp_value_label;
    lv_obj_t *main_scr_humid_value_label;
    lv_obj_t *main_scr_co2_value_label;
    lv_obj_t *main_scr_month_label;
    lv_obj_t *main_scr_date_value_label;
    lv_obj_t *main_scr_dayofweek_value_label;
    lv_obj_t *main_scr_battery_status_label;
    lv_obj_t *main_scr_battery_capacity_label;
    lv_obj_t *submain_back_to_main_btn;
    lv_obj_t *submain_scr_enter_pomodoro_btn;
    lv_obj_t *submain_scr_enter_time_setting_btn;
    lv_obj_t *submain_scr_enter_mp3_btn;
    lv_obj_t *submain_scr_enter_power_setting_btn;
    lv_obj_t *submain_scr_enter_power_setting_btn_1;
    lv_obj_t *submain_scr_enter_vocabulary_btn;
    lv_obj_t *submain_version_label;
    lv_obj_t *mp3_scr_back_to_main_btn;
    lv_obj_t *mp3_scr_musictitle_label;
    lv_obj_t *mp3_scr_play_progress;
    lv_obj_t *mp3_scr_backward_btn;
    lv_obj_t *mp3_scr_play_pause_btn;
    lv_obj_t *mp3_scr_forward_btn;
    lv_obj_t *mp3_scr_volume_slider;
    lv_obj_t *mp3_scr_current_total_time_label;
    lv_obj_t *mp3_scr_file_count_label;
    lv_obj_t *time_setting_scr_back_to_main_btn;
    lv_obj_t *time_setting_scr_year_btn;
    lv_obj_t *time_setting_scr_month_btn;
    lv_obj_t *time_setting_scr_day_btn;
    lv_obj_t *time_setting_scr_weekday_btn;
    lv_obj_t *time_setting_scr_hour_btn;
    lv_obj_t *time_setting_scr_minute_btn;
    lv_obj_t *pomodoro_back_to_main_btn;
    lv_obj_t *pomodoro_scr_start_pause_btn;
    lv_obj_t *pomodoro_scr_reset_btn;
    lv_obj_t *pomodoro_scr_skip_btn;
    lv_obj_t *pomodoro_scr_arc_progress;
    lv_obj_t *pomodoro_scr_timer_label;
    lv_obj_t *pomodoro_scr_working_status_label;
    lv_obj_t *pomodoro_scr_nowtime_label;
    lv_obj_t *pomodoro_scr_nap_cnt;
    lv_obj_t *pomodoro_scr_focus_cnt;
    lv_obj_t *message_scr_content_label;
    lv_obj_t *message_scr_title_label;
    lv_obj_t *message_scr_btn;
    lv_obj_t *power_setting_scr_back_to_main_btn;
    lv_obj_t *power_setting_scr_lpm_checkbox;
    lv_obj_t *power_setting_scr_auto_sleep_checkbox;
    lv_obj_t *power_setting_scr_charge_limit_slider;
    lv_obj_t *power_setting_scr_charge_limit_label;
    lv_obj_t *power_setting_scr_start_hour_btn;
    lv_obj_t *power_setting_scr_start_minute_btn;
    lv_obj_t *power_setting_scr_end_hour_btn;
    lv_obj_t *power_setting_scr_end_minute_btn;
    lv_obj_t *data_sync_back_to_main_btn;
    lv_obj_t *data_sync_scr_ble_checkbox;
    lv_obj_t *data_sync_scr_ble_status_label;
    lv_obj_t *vocabulary;
    lv_obj_t *vocabulary_back_to_main_btn;
    lv_obj_t *vocabulary_scr_word_label;
    lv_obj_t *vocabulary_scr_phonetic_label;
    lv_obj_t *vocabulary_scr_meaning_label;
    lv_obj_t *vocabulary_scr_example_label;
    lv_obj_t *vocabulary_scr_progress_label;
    lv_obj_t *vocabulary_scr_count_label;
    lv_obj_t *vocabulary_scr_known_btn;
    lv_obj_t *vocabulary_scr_unknown_btn;
} objects_t;

extern objects_t objects;

void create_screen_start();
void tick_screen_start();

void create_screen_main();
void tick_screen_main();

void create_screen_sub_main();
void tick_screen_sub_main();

void create_screen_mp3();
void tick_screen_mp3();

void create_screen_time_setting();
void tick_screen_time_setting();

void create_screen_pomodoro();
void tick_screen_pomodoro();

void create_screen_message();
void tick_screen_message();

void create_screen_power_setting();
void tick_screen_power_setting();

void create_screen_data_sync();
void tick_screen_data_sync();

void create_screen_vocabulary();
void tick_screen_vocabulary();

void tick_screen_by_id(enum ScreensEnum screenId);
void tick_screen(int screen_index);

void create_screens();

#ifdef __cplusplus
}
#endif

#endif /*EEZ_LVGL_UI_SCREENS_H*/