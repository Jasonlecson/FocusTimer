#ifndef EEZ_LVGL_UI_EVENTS_H
#define EEZ_LVGL_UI_EVENTS_H

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

extern void action_goto_submain_btn(lv_event_t * e);
extern void action_back_to_main_btn(lv_event_t * e);
extern void action_main_scr(lv_event_t * e);
extern void action_submain_scr_enter_pomodoro_btn(lv_event_t * e);
extern void action_submain_scr_enter_mp3_btn(lv_event_t * e);
extern void action_submain_scr_enter_time_setting_btn(lv_event_t * e);
extern void action_submain_scr_enter_power_setting_btn(lv_event_t * e);
extern void action_pomodoro_scr(lv_event_t * e);
extern void action_pomodoro_scr_start_pause_btn(lv_event_t * e);
extern void action_pomodoro_scr_reset_btn(lv_event_t * e);
extern void action_pomodoro_scr_skip_btn(lv_event_t * e);
extern void action_message_scr_btn(lv_event_t * e);
extern void action_mp3_scr(lv_event_t * e);
extern void action_mp3_scr_backward_btn(lv_event_t * e);
extern void action_mp3_scr_play_pause_btn(lv_event_t * e);
extern void action_mp3_scr_forward_btn(lv_event_t * e);
extern void action_mp3_scr_volume_slider(lv_event_t * e);
extern void action_time_setting_scr_date_btn(lv_event_t * e);
extern void action_time_setting_scr(lv_event_t * e);
extern void action_power_setting_scr_charge_limit_slider(lv_event_t * e);
extern void action_power_setting_scr(lv_event_t * e);
extern void action_data_sync_scr(lv_event_t * e);
extern void action_submain_scr_enter_data_sync_scr(lv_event_t * e);
extern void action_power_setting_scr_time_btn(lv_event_t * e);
extern void action_submain_scr(lv_event_t * e);
extern void action_submain_scr_enter_vocabulary_btn(lv_event_t * e);
extern void action_submain_scr_game_btn(lv_event_t * e);
extern void action_submain_scr_enter_reader_btn(lv_event_t * e);
extern void action_vocabulary_scr(lv_event_t * e);
extern void action_vocabulary_scr_known_btn(lv_event_t * e);
extern void action_vocabulary_scr_unknown_btn(lv_event_t * e);

#ifdef __cplusplus
}
#endif

#endif /*EEZ_LVGL_UI_EVENTS_H*/