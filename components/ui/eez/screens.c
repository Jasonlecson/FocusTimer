#include <string.h>

#include "screens.h"
#include "images.h"
#include "fonts.h"
#include "actions.h"
#include "vars.h"
#include "styles.h"
#include "ui.h"
#include "ui_font_ipa_20.h"
#include "vocabulary_screen_calls.h"
#include "submain_nav.h"
#include "ui_app_host.h"

#include <stdint.h>

#include <string.h>

objects_t objects;

//
// Event handlers
//

lv_obj_t *tick_value_change_obj;

//
// Screens
//

void create_screen_start() {
    lv_obj_t *obj = lv_obj_create(0);
    objects.start = obj;
    lv_obj_set_pos(obj, 0, 0);
    lv_obj_set_size(obj, 384, 168);
    add_style_screen_style_dark(obj);
    {
        lv_obj_t *parent_obj = obj;
        {
            lv_obj_t *obj = lv_label_create(parent_obj);
            lv_obj_set_pos(obj, 24, 58);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_text_font(obj, &ui_font_dyna_puff_medium, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_letter_space(obj, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "FocusTimer");
        }
    }
    
    tick_screen_start();
}

void tick_screen_start() {
}

void create_screen_main() {
    lv_obj_t *obj = lv_obj_create(0);
    objects.main = obj;
    lv_obj_set_pos(obj, 0, 0);
    lv_obj_set_size(obj, 384, 168);
    lv_obj_add_event_cb(obj, action_main_scr, LV_EVENT_SCREEN_LOADED, (void *)0);
    lv_obj_add_event_cb(obj, action_main_scr, LV_EVENT_SCREEN_UNLOADED, (void *)0);
    add_style_screen_style_dark(obj);
    {
        lv_obj_t *parent_obj = obj;

        /* 左上：轻量电池状态 */
        {
            // main_scr_battery_status_label
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.main_scr_battery_status_label = obj;
            lv_obj_set_pos(obj, 10, 5);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_text_font(obj, &ui_font_custom_symbol_fa_pro_regular_16, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "\xEF\x8D\xB6");
        }
        {
            // main_scr_battery_capacity_label
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.main_scr_battery_capacity_label = obj;
            lv_obj_set_pos(obj, 32, 3);
            lv_obj_set_size(obj, 60, 20);
            add_style_label_style(obj);
            lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "100%");
        }

        /* 左侧：超大时间，占约 2/3 屏宽 */
        {
            // main_scr_time_label
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.main_scr_time_label = obj;
            lv_obj_set_pos(obj, 0, 24);
            lv_obj_set_size(obj, 272, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_text_font(obj, &ui_font_roboto_condensed_3_100, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_letter_space(obj, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "12:00");
        }

        /* 右侧：黑色日历卡，形成强对比与视觉锚点 */
        {
            lv_obj_t *card = lv_obj_create(parent_obj);
            lv_obj_remove_style_all(card);
            lv_obj_set_pos(card, 276, 0);
            lv_obj_set_size(card, 108, 132);
            lv_obj_remove_flag(card, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_set_style_bg_color(card, lv_color_hex(0xff000000), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_bg_opa(card, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_border_width(card, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_radius(card, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_pad_all(card, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        {
            // main_scr_month_label
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.main_scr_month_label = obj;
            lv_obj_set_pos(obj, 276, 4);
            lv_obj_set_size(obj, 108, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_text_color(obj, lv_color_hex(0xffffffff), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "2026年12月");
        }
        {
            // main_scr_date_value_label（日历卡内显示大号“日”）
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.main_scr_date_value_label = obj;
            lv_obj_set_pos(obj, 276, 26);
            lv_obj_set_size(obj, 108, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_text_color(obj, lv_color_hex(0xffffffff), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_font(obj, &ui_font_roboto_condensed_3_40, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "29");
        }
        {
            // main_scr_dayofweek_value_label
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.main_scr_dayofweek_value_label = obj;
            lv_obj_set_pos(obj, 276, 76);
            lv_obj_set_size(obj, 108, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_text_color(obj, lv_color_hex(0xffffffff), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "星期四");
        }

        /* 日历卡右下：菜单箭头，聚焦时白底黑字 */
        {
            // main_scr_goto_submain_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.main_scr_goto_submain_btn = obj;
            lv_obj_set_pos(obj, 344, 98);
            lv_obj_set_size(obj, 28, 26);
            lv_obj_add_event_cb(obj, action_goto_submain_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            add_style_btn_style(obj);
            /* 黑底日历卡：默认白箭头透明底；聚焦/按下白底黑字 */
            lv_obj_set_style_radius(obj, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_border_width(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_shadow_width(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_color(obj, lv_color_hex(0xffffffff), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_radius(obj, 6, LV_PART_MAIN | LV_STATE_FOCUSED);
            lv_obj_set_style_border_width(obj, 0, LV_PART_MAIN | LV_STATE_FOCUSED);
            lv_obj_set_style_shadow_width(obj, 0, LV_PART_MAIN | LV_STATE_FOCUSED);
            lv_obj_set_style_bg_color(obj, lv_color_hex(0xffffffff), LV_PART_MAIN | LV_STATE_FOCUSED);
            lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_FOCUSED);
            lv_obj_set_style_text_color(obj, lv_color_hex(0xff000000), LV_PART_MAIN | LV_STATE_FOCUSED);
            lv_obj_set_style_radius(obj, 6, LV_PART_MAIN | LV_STATE_FOCUS_KEY);
            lv_obj_set_style_border_width(obj, 0, LV_PART_MAIN | LV_STATE_FOCUS_KEY);
            lv_obj_set_style_shadow_width(obj, 0, LV_PART_MAIN | LV_STATE_FOCUS_KEY);
            lv_obj_set_style_bg_color(obj, lv_color_hex(0xffffffff), LV_PART_MAIN | LV_STATE_FOCUS_KEY);
            lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_FOCUS_KEY);
            lv_obj_set_style_text_color(obj, lv_color_hex(0xff000000), LV_PART_MAIN | LV_STATE_FOCUS_KEY);
            lv_obj_set_style_radius(obj, 6, LV_PART_MAIN | LV_STATE_PRESSED);
            lv_obj_set_style_border_width(obj, 0, LV_PART_MAIN | LV_STATE_PRESSED);
            lv_obj_set_style_bg_color(obj, lv_color_hex(0xffffffff), LV_PART_MAIN | LV_STATE_PRESSED);
            lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_PRESSED);
            lv_obj_set_style_text_color(obj, lv_color_hex(0xff000000), LV_PART_MAIN | LV_STATE_PRESSED);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_align(obj, LV_ALIGN_CENTER, 0, 0);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_20, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, ">");
                }
            }
        }

        /* 底部信息栏：三等分，1px 分隔 */
        {
            lv_obj_t *line = lv_obj_create(parent_obj);
            lv_obj_remove_style_all(line);
            lv_obj_set_pos(line, 0, 133);
            lv_obj_set_size(line, 384, 1);
            lv_obj_remove_flag(line, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_remove_flag(line, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_set_style_bg_color(line, lv_color_hex(0xff000000), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_bg_opa(line, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_border_width(line, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            for (int i = 1; i < 3; i++) {
                lv_obj_t *div = lv_obj_create(parent_obj);
                lv_obj_remove_style_all(div);
                lv_obj_set_pos(div, 128 * i, 139);
                lv_obj_set_size(div, 1, 23);
                lv_obj_remove_flag(div, LV_OBJ_FLAG_CLICKABLE);
                lv_obj_remove_flag(div, LV_OBJ_FLAG_SCROLLABLE);
                lv_obj_set_style_bg_color(div, lv_color_hex(0xff000000), LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_obj_set_style_bg_opa(div, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_obj_set_style_border_width(div, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            }
        }
        {
            lv_obj_t *lbl = lv_label_create(parent_obj);
            lv_obj_set_pos(lbl, 12, 141);
            lv_obj_set_size(lbl, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            lv_obj_set_style_text_font(lbl, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_color(lbl, lv_color_hex(0xff000000), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(lbl, "温度");

            lbl = lv_label_create(parent_obj);
            lv_obj_set_pos(lbl, 140, 141);
            lv_obj_set_size(lbl, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            lv_obj_set_style_text_font(lbl, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_color(lbl, lv_color_hex(0xff000000), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(lbl, "湿度");

            lbl = lv_label_create(parent_obj);
            lv_obj_set_pos(lbl, 266, 141);
            lv_obj_set_size(lbl, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            lv_obj_set_style_text_font(lbl, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_color(lbl, lv_color_hex(0xff000000), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(lbl, "CO2");
        }
        {
            // main_scr_temp_value_label
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.main_scr_temp_value_label = obj;
            lv_obj_set_pos(obj, 52, 141);
            lv_obj_set_size(obj, 64, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "00.0℃");
        }
        {
            // main_scr_humid_value_label
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.main_scr_humid_value_label = obj;
            lv_obj_set_pos(obj, 180, 141);
            lv_obj_set_size(obj, 64, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "00.0%");
        }
        {
            // main_scr_co2_value_label
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.main_scr_co2_value_label = obj;
            lv_obj_set_pos(obj, 300, 141);
            lv_obj_set_size(obj, 76, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "0000ppm");
        }
    }

    tick_screen_main();
}

void tick_screen_main() {
}

static void submain_apply_tile_style(lv_obj_t *obj)
{
    add_style_btn_style(obj);
    /* 默认无框、白底黑字；聚焦时黑色圆角反白卡片 */
    lv_obj_set_style_radius(obj, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(obj, lv_color_hex(0xff000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(obj, 6, LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_bg_color(obj, lv_color_hex(0xff000000), LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(obj, 0, LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_shadow_width(obj, 0, LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_text_color(obj, lv_color_hex(0xffffffff), LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_radius(obj, 6, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(obj, 0, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(obj, lv_color_hex(0xff000000), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_text_color(obj, lv_color_hex(0xffffffff), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_radius(obj, 6, LV_PART_MAIN | LV_STATE_FOCUS_KEY);
    lv_obj_set_style_bg_color(obj, lv_color_hex(0xff000000), LV_PART_MAIN | LV_STATE_FOCUS_KEY);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_FOCUS_KEY);
    lv_obj_set_style_border_width(obj, 0, LV_PART_MAIN | LV_STATE_FOCUS_KEY);
    lv_obj_set_style_text_color(obj, lv_color_hex(0xffffffff), LV_PART_MAIN | LV_STATE_FOCUS_KEY);
}

void create_screen_sub_main() {
    lv_obj_t *obj = lv_obj_create(0);
    objects.sub_main = obj;
    lv_obj_set_pos(obj, 0, 0);
    lv_obj_set_size(obj, 384, 168);
    lv_obj_add_event_cb(obj, action_submain_scr, LV_EVENT_SCREEN_LOAD_START, (void *)0);
    add_style_screen_style_dark(obj);

    lv_obj_t *pages = lv_obj_create(obj);
    lv_obj_remove_style_all(pages);
    lv_obj_set_pos(pages, 0, 0);
    lv_obj_set_size(pages, 384, 168);
    lv_obj_remove_flag(pages, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(pages, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(pages, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(pages, LV_SCROLLBAR_MODE_OFF);
    lv_obj_remove_flag(pages, LV_OBJ_FLAG_SCROLL_ELASTIC);
    lv_obj_set_style_bg_opa(pages, LV_OPA_TRANSP, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(pages, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(pages, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(pages, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *page1 = lv_obj_create(pages);
    lv_obj_remove_style_all(page1);
    lv_obj_set_pos(page1, 0, 0);
    lv_obj_set_size(page1, 384, 168);
    lv_obj_remove_flag(page1, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(page1, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(page1, LV_OPA_TRANSP, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(page1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(page1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    {
        lv_obj_t *parent_obj = page1;
        {
            // submain_back_to_main_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.submain_back_to_main_btn = obj;
            lv_obj_set_pos(obj, 4, 4);
            lv_obj_set_size(obj, 26, 28);
            lv_obj_add_event_cb(obj, action_back_to_main_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            submain_apply_tile_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, -1, 1);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_20, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "<");
                }
            }
        }
        {
            // submain_scr_enter_pomodoro_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.submain_scr_enter_pomodoro_btn = obj;
            lv_obj_set_pos(obj, 42, 18);
            lv_obj_set_size(obj, 90, 52);
            lv_obj_add_event_cb(obj, action_submain_scr_enter_pomodoro_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            submain_apply_tile_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_text_font(obj, &ui_font_custom_symbol_solid_26, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_translate_y(obj, -8, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "\xEF\x80\x97");
                }
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_translate_y(obj, 11, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "番茄钟");
                }
            }
        }
        {
            // submain_scr_enter_time_setting_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.submain_scr_enter_time_setting_btn = obj;
            lv_obj_set_pos(obj, 147, 18);
            lv_obj_set_size(obj, 90, 52);
            lv_obj_add_event_cb(obj, action_submain_scr_enter_time_setting_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            submain_apply_tile_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_text_font(obj, &ui_font_custom_symbol_solid_26, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_translate_y(obj, -8, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "\xEF\x80\x93");
                }
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_translate_y(obj, 11, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "时间");
                }
            }
        }
        {
            // submain_scr_enter_mp3_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.submain_scr_enter_mp3_btn = obj;
            lv_obj_set_pos(obj, 252, 18);
            lv_obj_set_size(obj, 90, 52);
            lv_obj_add_event_cb(obj, action_submain_scr_enter_mp3_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            submain_apply_tile_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_text_font(obj, &ui_font_custom_symbol_solid_26, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_translate_y(obj, -8, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "\xEF\x80\x81");
                }
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_translate_y(obj, 11, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "MP3");
                }
            }
        }
        {
            // submain_scr_enter_power_setting_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.submain_scr_enter_power_setting_btn = obj;
            lv_obj_set_pos(obj, 42, 82);
            lv_obj_set_size(obj, 90, 52);
            lv_obj_add_event_cb(obj, action_submain_scr_enter_power_setting_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            submain_apply_tile_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_text_font(obj, &ui_font_custom_symbol_solid_26, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_translate_y(obj, -8, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "\xEF\x80\x91");
                }
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_translate_y(obj, 11, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "电源");
                }
            }
        }
        {
            // submain_scr_enter_power_setting_btn_1
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.submain_scr_enter_power_setting_btn_1 = obj;
            lv_obj_set_pos(obj, 147, 82);
            lv_obj_set_size(obj, 90, 52);
            lv_obj_add_event_cb(obj, action_submain_scr_enter_data_sync_scr, LV_EVENT_SHORT_CLICKED, (void *)0);
            submain_apply_tile_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_text_font(obj, &ui_font_custom_symbol_solid_26, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_translate_y(obj, -8, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "\xEF\x80\xA1");
                }
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_translate_y(obj, 11, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "同步");
                }
            }
        }
        {
            // submain_scr_enter_vocabulary_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.submain_scr_enter_vocabulary_btn = obj;
            lv_obj_set_pos(obj, 252, 82);
            lv_obj_set_size(obj, 90, 52);
            lv_obj_add_event_cb(obj, action_submain_scr_enter_vocabulary_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            submain_apply_tile_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_text_font(obj, &ui_font_custom_symbol_solid_26, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_translate_y(obj, -8, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "\xEF\x80\xAD");
                }
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_translate_y(obj, 11, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "单词");
                }
            }
        }
        {
            // submain_version_label
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.submain_version_label = obj;
            lv_obj_set_pos(obj, 10, 145);
            lv_obj_set_size(obj, 60, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "v0.0.0");
        }
    }
    
    lv_obj_t *page2 = lv_obj_create(pages);
    lv_obj_remove_style_all(page2);
    lv_obj_set_pos(page2, 384, 0);
    lv_obj_set_size(page2, 384, 168);
    lv_obj_remove_flag(page2, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(page2, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(page2, LV_OPA_TRANSP, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(page2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(page2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    {
        lv_obj_t *parent_obj = page2;
        static const struct {
            const char *icon;
            const char *name;
            int x;
            int y;
            int game_index; /* -1 表示阅读器入口 */
        } game_tiles[6] = {
            {"\xEF\x80\x89", "打砖块", 42, 18, 0},
            {"\xEF\x92\xBA", "Flappy", 147, 18, 1},
            {"\xEF\x89\x8D", "记忆翻牌", 252, 18, 2},
            {"\xEF\xA2\x91", "四选一", 42, 82, 3},
            {"\xEF\x80\xAD", "阅读", 147, 82, -1},
            {"\xEF\x81\x8E", "迷宫", 252, 82, 4},
        };
        for (int i = 0; i < 6; i++)
        {
            lv_obj_t *btn = lv_button_create(parent_obj);
            lv_obj_set_pos(btn, game_tiles[i].x, game_tiles[i].y);
            lv_obj_set_size(btn, 90, 52);
            if (game_tiles[i].game_index >= 0)
            {
                lv_obj_add_event_cb(btn, action_submain_scr_game_btn, LV_EVENT_SHORT_CLICKED,
                                    (void *)(uintptr_t)game_tiles[i].game_index);
            }
            else
            {
                lv_obj_add_event_cb(btn, action_submain_scr_enter_reader_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            }
            submain_apply_tile_style(btn);
            {
                lv_obj_t *icon = lv_label_create(btn);
                lv_obj_set_size(icon, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                add_style_btn_label_style(icon);
                lv_obj_set_style_text_font(icon, &ui_font_custom_symbol_solid_26, LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_obj_set_style_align(icon, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_obj_set_style_translate_y(icon, -8, LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_label_set_text_static(icon, game_tiles[i].icon);
            }
            {
                lv_obj_t *lbl = lv_label_create(btn);
                lv_obj_set_size(lbl, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                add_style_btn_label_style(lbl);
                lv_obj_set_style_text_font(lbl, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_obj_set_style_align(lbl, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_obj_set_style_translate_y(lbl, 11, LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_label_set_text_static(lbl, game_tiles[i].name);
            }
        }
    }

    lv_obj_t *dot1 = lv_obj_create(obj);
    lv_obj_remove_style_all(dot1);
    lv_obj_set_pos(dot1, 181, 154);
    lv_obj_set_size(dot1, 6, 6);
    lv_obj_remove_flag(dot1, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(dot1, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(dot1, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dot1, lv_color_hex(0xff000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(dot1, lv_color_hex(0xff000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(dot1, 1, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *dot2 = lv_obj_create(obj);
    lv_obj_remove_style_all(dot2);
    lv_obj_set_pos(dot2, 197, 154);
    lv_obj_set_size(dot2, 6, 6);
    lv_obj_remove_flag(dot2, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(dot2, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(dot2, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dot2, lv_color_hex(0xffffffff), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(dot2, lv_color_hex(0xff000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(dot2, 1, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *page_label = lv_label_create(obj);
    lv_obj_set_pos(page_label, 320, 145);
    lv_obj_set_size(page_label, 54, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(page_label, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(page_label, lv_color_hex(0xff000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(page_label, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text_static(page_label, "工具");

    submain_nav_bind(pages, dot1, dot2, page_label);

    tick_screen_sub_main();
}

void tick_screen_sub_main() {
}

void create_screen_mp3() {
    lv_obj_t *obj = lv_obj_create(0);
    objects.mp3 = obj;
    lv_obj_set_pos(obj, 0, 0);
    lv_obj_set_size(obj, 384, 168);
    lv_obj_add_event_cb(obj, action_mp3_scr, LV_EVENT_SCREEN_LOADED, (void *)0);
    lv_obj_add_event_cb(obj, action_mp3_scr, LV_EVENT_SCREEN_UNLOADED, (void *)0);
    add_style_screen_style_dark(obj);
    {
        lv_obj_t *parent_obj = obj;
        {
            // mp3_scr_back_to_main_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.mp3_scr_back_to_main_btn = obj;
            lv_obj_set_pos(obj, 6, 5);
            lv_obj_set_size(obj, 38, 29);
            lv_obj_add_event_cb(obj, action_back_to_main_btn, LV_EVENT_SHORT_CLICKED, (void *)1);
            add_style_btn_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, -1, 1);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_20, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "<-");
                }
            }
        }
        {
            lv_obj_t *obj = lv_label_create(parent_obj);
            lv_obj_set_pos(obj, 338, 124);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_text_font(obj, &ui_font_custom_symbol_fa_pro_regular_26, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "");
        }
        {
            lv_obj_t *obj = lv_label_create(parent_obj);
            lv_obj_set_pos(obj, 173, 5);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_label_set_text_static(obj, "MP3");
        }
        {
            // mp3_scr_musictitle_label
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.mp3_scr_musictitle_label = obj;
            lv_obj_set_pos(obj, 52, 29);
            lv_obj_set_size(obj, 279, 50);
            add_style_label_style(obj);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "音乐标题");
        }
        {
            // mp3_scr_play_progress
            lv_obj_t *obj = lv_slider_create(parent_obj);
            objects.mp3_scr_play_progress = obj;
            lv_obj_set_pos(obj, 79, 131);
            lv_obj_set_size(obj, 229, 6);
            lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_CLICK_FOCUSABLE);
            add_style_progress_bar_style(obj);
            lv_obj_set_style_bg_opa(obj, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
            lv_obj_set_style_bg_color(obj, lv_color_hex(0xff000000), LV_PART_KNOB | LV_STATE_DEFAULT);
            lv_obj_set_style_pad_top(obj, 2, LV_PART_KNOB | LV_STATE_DEFAULT);
            lv_obj_set_style_pad_bottom(obj, 2, LV_PART_KNOB | LV_STATE_DEFAULT);
            lv_obj_set_style_pad_left(obj, 2, LV_PART_KNOB | LV_STATE_DEFAULT);
            lv_obj_set_style_pad_right(obj, 2, LV_PART_KNOB | LV_STATE_DEFAULT);
        }
        {
            // mp3_scr_backward_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.mp3_scr_backward_btn = obj;
            lv_obj_set_pos(obj, 114, 88);
            lv_obj_set_size(obj, 32, 32);
            lv_obj_add_event_cb(obj, action_mp3_scr_backward_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            add_style_btn_style(obj);
            ui_app_round_btn(obj, 15);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, -10, -9);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_text_font(obj, &ui_font_custom_symbol_fa_pro_regular_26, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "");
                }
            }
        }
        {
            // mp3_scr_play_pause_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.mp3_scr_play_pause_btn = obj;
            lv_obj_set_pos(obj, 176, 88);
            lv_obj_set_size(obj, 32, 32);
            lv_obj_add_event_cb(obj, action_mp3_scr_play_pause_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            add_style_btn_style(obj);
            ui_app_round_btn(obj, 15);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, -16, -9);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_text_font(obj, &ui_font_custom_symbol_fa_pro_regular_26, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "");
                }
            }
        }
        {
            // mp3_scr_forward_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.mp3_scr_forward_btn = obj;
            lv_obj_set_pos(obj, 237, 88);
            lv_obj_set_size(obj, 32, 32);
            lv_obj_add_event_cb(obj, action_mp3_scr_forward_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            add_style_btn_style(obj);
            ui_app_round_btn(obj, 15);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, -10, -9);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_text_font(obj, &ui_font_custom_symbol_fa_pro_regular_26, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "");
                }
            }
        }
        {
            // mp3_scr_volume_slider
            lv_obj_t *obj = lv_slider_create(parent_obj);
            objects.mp3_scr_volume_slider = obj;
            lv_obj_set_pos(obj, 348, 20);
            lv_obj_set_size(obj, 10, 100);
            lv_slider_set_range(obj, 0, 10);
            lv_slider_set_value(obj, 2, LV_ANIM_OFF);
            lv_obj_add_event_cb(obj, action_mp3_scr_volume_slider, LV_EVENT_VALUE_CHANGED, (void *)0);
            add_style_progress_bar_style(obj);
        }
        {
            // mp3_scr_current_total_time_label
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.mp3_scr_current_total_time_label = obj;
            lv_obj_set_pos(obj, 178, 138);
            lv_obj_set_size(obj, 130, 24);
            add_style_label_style(obj);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "00:00/00:00");
        }
        {
            // mp3_scr_file_count_label
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.mp3_scr_file_count_label = obj;
            lv_obj_set_pos(obj, -5, 93);
            lv_obj_set_size(obj, 99, 24);
            add_style_label_style(obj);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "1/100");
        }
    }
    
    tick_screen_mp3();
}

void tick_screen_mp3() {
}

void create_screen_time_setting() {
    lv_obj_t *obj = lv_obj_create(0);
    objects.time_setting = obj;
    lv_obj_set_pos(obj, 0, 0);
    lv_obj_set_size(obj, 384, 168);
    lv_obj_add_event_cb(obj, action_time_setting_scr, LV_EVENT_SCREEN_LOAD_START, (void *)0);
    lv_obj_add_event_cb(obj, action_time_setting_scr, LV_EVENT_SCREEN_UNLOAD_START, (void *)0);
    add_style_screen_style_dark(obj);
    {
        lv_obj_t *parent_obj = obj;
        {
            // time_setting_scr_back_to_main_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.time_setting_scr_back_to_main_btn = obj;
            lv_obj_set_pos(obj, 6, 5);
            lv_obj_set_size(obj, 38, 29);
            lv_obj_add_event_cb(obj, action_back_to_main_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            add_style_btn_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, -1, 1);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_20, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "<-");
                }
            }
        }
        {
            lv_obj_t *obj = lv_label_create(parent_obj);
            lv_obj_set_pos(obj, 0, -64);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_20, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "时间设置");
        }
        {
            lv_obj_t *obj = lv_label_create(parent_obj);
            lv_obj_set_pos(obj, -89, -29);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_20, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "年");
        }
        {
            lv_obj_t *obj = lv_label_create(parent_obj);
            lv_obj_set_pos(obj, -7, -29);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_20, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "月");
        }
        {
            lv_obj_t *obj = lv_label_create(parent_obj);
            lv_obj_set_pos(obj, 71, -29);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_20, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "日");
        }
        {
            // time_setting_scr_year_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.time_setting_scr_year_btn = obj;
            lv_obj_set_pos(obj, 33, 40);
            lv_obj_set_size(obj, 60, 26);
            lv_obj_add_event_cb(obj, action_time_setting_scr_date_btn, LV_EVENT_CLICKED, (void *)0);
            lv_obj_add_event_cb(obj, action_time_setting_scr_date_btn, LV_EVENT_KEY, (void *)0);
            lv_obj_add_event_cb(obj, action_time_setting_scr_date_btn, LV_EVENT_DEFOCUSED, (void *)0);
            add_style_btn_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, 0, 2);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "2026");
                }
            }
        }
        {
            // time_setting_scr_month_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.time_setting_scr_month_btn = obj;
            lv_obj_set_pos(obj, 126, 40);
            lv_obj_set_size(obj, 39, 26);
            lv_obj_add_event_cb(obj, action_time_setting_scr_date_btn, LV_EVENT_CLICKED, (void *)1);
            lv_obj_add_event_cb(obj, action_time_setting_scr_date_btn, LV_EVENT_DEFOCUSED, (void *)1);
            lv_obj_add_event_cb(obj, action_time_setting_scr_date_btn, LV_EVENT_KEY, (void *)1);
            add_style_btn_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, -1, 2);
                    lv_obj_set_size(obj, 37, 24);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "4");
                }
            }
        }
        {
            // time_setting_scr_day_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.time_setting_scr_day_btn = obj;
            lv_obj_set_pos(obj, 206, 40);
            lv_obj_set_size(obj, 39, 26);
            lv_obj_add_event_cb(obj, action_time_setting_scr_date_btn, LV_EVENT_CLICKED, (void *)2);
            lv_obj_add_event_cb(obj, action_time_setting_scr_date_btn, LV_EVENT_DEFOCUSED, (void *)2);
            lv_obj_add_event_cb(obj, action_time_setting_scr_date_btn, LV_EVENT_KEY, (void *)2);
            add_style_btn_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, 0, 1);
                    lv_obj_set_size(obj, 37, 24);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "20");
                }
            }
        }
        {
            // time_setting_scr_weekday_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.time_setting_scr_weekday_btn = obj;
            lv_obj_set_pos(obj, 283, 40);
            lv_obj_set_size(obj, 74, 26);
            lv_obj_add_event_cb(obj, action_time_setting_scr_date_btn, LV_EVENT_CLICKED, (void *)3);
            lv_obj_add_event_cb(obj, action_time_setting_scr_date_btn, LV_EVENT_DEFOCUSED, (void *)3);
            lv_obj_add_event_cb(obj, action_time_setting_scr_date_btn, LV_EVENT_KEY, (void *)3);
            add_style_btn_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, 0, 1);
                    lv_obj_set_size(obj, 74, 24);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "星期一");
                }
            }
        }
        {
            // time_setting_scr_hour_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.time_setting_scr_hour_btn = obj;
            lv_obj_set_pos(obj, 126, 84);
            lv_obj_set_size(obj, 39, 26);
            lv_obj_add_event_cb(obj, action_time_setting_scr_date_btn, LV_EVENT_CLICKED, (void *)4);
            lv_obj_add_event_cb(obj, action_time_setting_scr_date_btn, LV_EVENT_DEFOCUSED, (void *)4);
            lv_obj_add_event_cb(obj, action_time_setting_scr_date_btn, LV_EVENT_KEY, (void *)4);
            add_style_btn_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, 0, 1);
                    lv_obj_set_size(obj, 37, 24);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "00");
                }
            }
        }
        {
            // time_setting_scr_minute_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.time_setting_scr_minute_btn = obj;
            lv_obj_set_pos(obj, 206, 84);
            lv_obj_set_size(obj, 39, 26);
            lv_obj_add_event_cb(obj, action_time_setting_scr_date_btn, LV_EVENT_CLICKED, (void *)5);
            lv_obj_add_event_cb(obj, action_time_setting_scr_date_btn, LV_EVENT_DEFOCUSED, (void *)5);
            lv_obj_add_event_cb(obj, action_time_setting_scr_date_btn, LV_EVENT_KEY, (void *)5);
            add_style_btn_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, 0, 1);
                    lv_obj_set_size(obj, 37, 24);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "00");
                }
            }
        }
        {
            lv_obj_t *obj = lv_label_create(parent_obj);
            lv_obj_set_pos(obj, -7, 14);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_20, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "时");
        }
        {
            lv_obj_t *obj = lv_label_create(parent_obj);
            lv_obj_set_pos(obj, 71, 14);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_20, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "分");
        }
    }
    
    tick_screen_time_setting();
}

void tick_screen_time_setting() {
}

void create_screen_pomodoro() {
    lv_obj_t *obj = lv_obj_create(0);
    objects.pomodoro = obj;
    lv_obj_set_pos(obj, 0, 0);
    lv_obj_set_size(obj, 384, 168);
    lv_obj_add_event_cb(obj, action_pomodoro_scr, LV_EVENT_SCREEN_LOAD_START, (void *)0);
    lv_obj_add_event_cb(obj, action_pomodoro_scr, LV_EVENT_SCREEN_UNLOAD_START, (void *)0);
    add_style_screen_style_dark(obj);
    {
        lv_obj_t *parent_obj = obj;
        {
            // pomodoro_back_to_main_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.pomodoro_back_to_main_btn = obj;
            lv_obj_set_pos(obj, 6, 5);
            lv_obj_set_size(obj, 38, 29);
            lv_obj_add_event_cb(obj, action_back_to_main_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            add_style_btn_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, -1, 1);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_20, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "<-");
                }
            }
        }
        {
            // pomodoro_scr_start_pause_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.pomodoro_scr_start_pause_btn = obj;
            lv_obj_set_pos(obj, 336, 12);
            lv_obj_set_size(obj, 40, 40);
            lv_obj_add_event_cb(obj, action_pomodoro_scr_start_pause_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            add_style_btn_style(obj);
            ui_app_round_btn(obj, 8);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, -13, -4);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_text_font(obj, &ui_font_custom_symbol_fa_pro_regular_26, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "");
                }
            }
        }
        {
            // pomodoro_scr_reset_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.pomodoro_scr_reset_btn = obj;
            lv_obj_set_pos(obj, 336, 64);
            lv_obj_set_size(obj, 40, 40);
            lv_obj_add_event_cb(obj, action_pomodoro_scr_reset_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            add_style_btn_style(obj);
            ui_app_round_btn(obj, 8);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, -11, -4);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_text_font(obj, &ui_font_custom_symbol_fa_pro_regular_26, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "");
                }
            }
        }
        {
            // pomodoro_scr_skip_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.pomodoro_scr_skip_btn = obj;
            lv_obj_set_pos(obj, 336, 116);
            lv_obj_set_size(obj, 40, 40);
            lv_obj_add_event_cb(obj, action_pomodoro_scr_skip_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            add_style_btn_style(obj);
            ui_app_round_btn(obj, 8);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, -10, -4);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_text_font(obj, &ui_font_custom_symbol_fa_pro_regular_26, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "");
                }
            }
        }
        {
            // pomodoro_scr_arc_progress
            lv_obj_t *obj = lv_arc_create(parent_obj);
            objects.pomodoro_scr_arc_progress = obj;
            lv_obj_set_pos(obj, 118, 10);
            lv_obj_set_size(obj, 148, 148);
            lv_arc_set_value(obj, 100);
            lv_arc_set_bg_start_angle(obj, 0);
            lv_arc_set_bg_end_angle(obj, 360);
            lv_arc_set_rotation(obj, -90);
            lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_CLICK_FOCUSABLE);
            add_style_arc(obj);
        }
        {
            // pomodoro_scr_timer_label
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.pomodoro_scr_timer_label = obj;
            lv_obj_set_pos(obj, 132, 54);
            lv_obj_set_size(obj, 120, 44);
            add_style_label_style(obj);
            lv_obj_set_style_text_font(obj, &ui_font_roboto_condensed_3_40, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_letter_space(obj, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "25:00");
        }
        {
            // pomodoro_scr_working_status_label
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.pomodoro_scr_working_status_label = obj;
            lv_obj_set_pos(obj, 142, 100);
            lv_obj_set_size(obj, 100, 22);
            add_style_label_style(obj);
            lv_obj_set_style_text_letter_space(obj, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "已暂停");
        }
        {
            lv_obj_t *obj = lv_label_create(parent_obj);
            lv_obj_set_pos(obj, 8, 48);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "休息");
        }
        {
            // pomodoro_scr_nap_cnt
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.pomodoro_scr_nap_cnt = obj;
            lv_obj_set_pos(obj, 48, 46);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_label_set_text_static(obj, "00");
        }
        {
            lv_obj_t *obj = lv_label_create(parent_obj);
            lv_obj_set_pos(obj, 8, 78);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "专注");
        }
        {
            // pomodoro_scr_focus_cnt
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.pomodoro_scr_focus_cnt = obj;
            lv_obj_set_pos(obj, 48, 76);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_label_set_text_static(obj, "00");
        }
        {
            // pomodoro_scr_nowtime_label
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.pomodoro_scr_nowtime_label = obj;
            lv_obj_set_pos(obj, 8, 128);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_20, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "00:00");
        }
    }
    
    tick_screen_pomodoro();
}

void tick_screen_pomodoro() {
}

void create_screen_message() {
    lv_obj_t *obj = lv_obj_create(0);
    objects.message = obj;
    lv_obj_set_pos(obj, 0, 0);
    lv_obj_set_size(obj, 384, 168);
    add_style_screen_style_dark(obj);
    {
        lv_obj_t *parent_obj = obj;
        {
            // message_scr_content_label
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.message_scr_content_label = obj;
            lv_obj_set_pos(obj, 82, 33);
            lv_obj_set_size(obj, 221, 80);
            add_style_label_style(obj);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "content1\ncontent2\ncontent3");
        }
        {
            // message_scr_title_label
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.message_scr_title_label = obj;
            lv_obj_set_pos(obj, 97, 5);
            lv_obj_set_size(obj, 191, 23);
            add_style_label_style(obj);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "title");
        }
        {
            // message_scr_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.message_scr_btn = obj;
            lv_obj_set_pos(obj, 143, 120);
            lv_obj_set_size(obj, 100, 35);
            lv_obj_add_event_cb(obj, action_message_scr_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            add_style_btn_style(obj);
            ui_app_round_btn(obj, 6);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, 0, 0);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "OK");
                }
            }
        }
    }
    
    tick_screen_message();
}

void tick_screen_message() {
}

void create_screen_power_setting() {
    lv_obj_t *obj = lv_obj_create(0);
    objects.power_setting = obj;
    lv_obj_set_pos(obj, 0, 0);
    lv_obj_set_size(obj, 384, 168);
    lv_obj_add_event_cb(obj, action_power_setting_scr, LV_EVENT_SCREEN_LOAD_START, (void *)0);
    lv_obj_add_event_cb(obj, action_power_setting_scr, LV_EVENT_SCREEN_UNLOAD_START, (void *)0);
    add_style_screen_style_dark(obj);
    {
        lv_obj_t *parent_obj = obj;
        {
            // power_setting_scr_back_to_main_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.power_setting_scr_back_to_main_btn = obj;
            lv_obj_set_pos(obj, 6, 5);
            lv_obj_set_size(obj, 38, 29);
            lv_obj_add_event_cb(obj, action_back_to_main_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            add_style_btn_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, -1, 1);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_20, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "<-");
                }
            }
        }
        {
            lv_obj_t *obj = lv_label_create(parent_obj);
            lv_obj_set_pos(obj, 25, 84);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_label_set_text_static(obj, "充电阈值");
        }
        {
            lv_obj_t *obj = lv_label_create(parent_obj);
            lv_obj_set_pos(obj, 152, 10);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_label_set_text_static(obj, "电源设置");
        }
        {
            // power_setting_scr_lpm_checkbox
            lv_obj_t *obj = lv_checkbox_create(parent_obj);
            objects.power_setting_scr_lpm_checkbox = obj;
            lv_obj_set_pos(obj, 27, 44);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            lv_checkbox_set_text(obj, "低功耗模式");
            add_style_checkbox_style(obj);
        }
        {
            // power_setting_scr_auto_sleep_checkbox
            lv_obj_t *obj = lv_checkbox_create(parent_obj);
            objects.power_setting_scr_auto_sleep_checkbox = obj;
            lv_obj_set_pos(obj, 219, 44);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            lv_checkbox_set_text(obj, "自动休眠");
            add_style_checkbox_style(obj);
        }
        {
            // power_setting_scr_charge_limit_slider
            lv_obj_t *obj = lv_slider_create(parent_obj);
            objects.power_setting_scr_charge_limit_slider = obj;
            lv_obj_set_pos(obj, 192, 89);
            lv_obj_set_size(obj, 145, 14);
            lv_slider_set_range(obj, 75, 95);
            lv_slider_set_value(obj, 80, LV_ANIM_OFF);
            lv_obj_add_event_cb(obj, action_power_setting_scr_charge_limit_slider, LV_EVENT_VALUE_CHANGED, (void *)0);
            add_style_progress_bar_style(obj);
        }
        {
            // power_setting_scr_charge_limit_label
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.power_setting_scr_charge_limit_label = obj;
            lv_obj_set_pos(obj, 110, 84);
            lv_obj_set_size(obj, 69, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "80%");
        }
        {
            lv_obj_t *obj = lv_label_create(parent_obj);
            lv_obj_set_pos(obj, 25, 119);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_label_set_text_static(obj, "休眠关屏时段");
        }
        {
            // power_setting_scr_start_hour_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.power_setting_scr_start_hour_btn = obj;
            lv_obj_set_pos(obj, 152, 118);
            lv_obj_set_size(obj, 39, 26);
            lv_obj_add_event_cb(obj, action_power_setting_scr_time_btn, LV_EVENT_CLICKED, (void *)0);
            lv_obj_add_event_cb(obj, action_power_setting_scr_time_btn, LV_EVENT_DEFOCUSED, (void *)0);
            lv_obj_add_event_cb(obj, action_power_setting_scr_time_btn, LV_EVENT_KEY, (void *)0);
            add_style_btn_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, 0, 1);
                    lv_obj_set_size(obj, 37, 24);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "22");
                }
            }
        }
        {
            // power_setting_scr_start_minute_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.power_setting_scr_start_minute_btn = obj;
            lv_obj_set_pos(obj, 202, 118);
            lv_obj_set_size(obj, 39, 26);
            lv_obj_add_event_cb(obj, action_power_setting_scr_time_btn, LV_EVENT_CLICKED, (void *)1);
            lv_obj_add_event_cb(obj, action_power_setting_scr_time_btn, LV_EVENT_DEFOCUSED, (void *)1);
            lv_obj_add_event_cb(obj, action_power_setting_scr_time_btn, LV_EVENT_KEY, (void *)1);
            add_style_btn_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, 0, 1);
                    lv_obj_set_size(obj, 37, 24);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "00");
                }
            }
        }
        {
            // power_setting_scr_end_hour_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.power_setting_scr_end_hour_btn = obj;
            lv_obj_set_pos(obj, 266, 118);
            lv_obj_set_size(obj, 39, 26);
            lv_obj_add_event_cb(obj, action_power_setting_scr_time_btn, LV_EVENT_CLICKED, (void *)2);
            lv_obj_add_event_cb(obj, action_power_setting_scr_time_btn, LV_EVENT_DEFOCUSED, (void *)2);
            lv_obj_add_event_cb(obj, action_power_setting_scr_time_btn, LV_EVENT_KEY, (void *)2);
            add_style_btn_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, 1, 1);
                    lv_obj_set_size(obj, 37, 24);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "06");
                }
            }
        }
        {
            // power_setting_scr_end_minute_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.power_setting_scr_end_minute_btn = obj;
            lv_obj_set_pos(obj, 316, 118);
            lv_obj_set_size(obj, 39, 26);
            lv_obj_add_event_cb(obj, action_power_setting_scr_time_btn, LV_EVENT_CLICKED, (void *)3);
            lv_obj_add_event_cb(obj, action_power_setting_scr_time_btn, LV_EVENT_DEFOCUSED, (void *)3);
            lv_obj_add_event_cb(obj, action_power_setting_scr_time_btn, LV_EVENT_KEY, (void *)3);
            add_style_btn_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, 0, 1);
                    lv_obj_set_size(obj, 37, 24);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "00");
                }
            }
        }
        {
            lv_obj_t *obj = lv_label_create(parent_obj);
            lv_obj_set_pos(obj, 246, 119);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_label_set_text_static(obj, "--");
        }
        {
            lv_obj_t *obj = lv_label_create(parent_obj);
            lv_obj_set_pos(obj, 194, 119);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_label_set_text_static(obj, ":");
        }
        {
            lv_obj_t *obj = lv_label_create(parent_obj);
            lv_obj_set_pos(obj, 308, 120);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_label_set_text_static(obj, ":");
        }
    }
    
    tick_screen_power_setting();
}

void tick_screen_power_setting() {
}

void create_screen_data_sync() {
    lv_obj_t *obj = lv_obj_create(0);
    objects.data_sync = obj;
    lv_obj_set_pos(obj, 0, 0);
    lv_obj_set_size(obj, 384, 168);
    lv_obj_add_event_cb(obj, action_data_sync_scr, LV_EVENT_SCREEN_LOAD_START, (void *)0);
    lv_obj_add_event_cb(obj, action_data_sync_scr, LV_EVENT_SCREEN_UNLOAD_START, (void *)0);
    add_style_screen_style_dark(obj);
    {
        lv_obj_t *parent_obj = obj;
        {
            // data_sync_back_to_main_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.data_sync_back_to_main_btn = obj;
            lv_obj_set_pos(obj, 6, 5);
            lv_obj_set_size(obj, 38, 29);
            lv_obj_add_event_cb(obj, action_back_to_main_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            add_style_btn_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, -1, 1);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_20, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "<-");
                }
            }
        }
        {
            lv_obj_t *obj = lv_label_create(parent_obj);
            lv_obj_set_pos(obj, 132, 8);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_label_set_text_static(obj, "蓝牙数据同步");
        }
        {
            // data_sync_scr_ble_checkbox
            lv_obj_t *obj = lv_checkbox_create(parent_obj);
            objects.data_sync_scr_ble_checkbox = obj;
            lv_obj_set_pos(obj, 73, 40);
            lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            lv_checkbox_set_text(obj, "蓝牙");
            add_style_checkbox_style(obj);
        }
        {
            // data_sync_scr_ble_status_label
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.data_sync_scr_ble_status_label = obj;
            lv_obj_set_pos(obj, 213, 42);
            lv_obj_set_size(obj, 171, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_label_set_text_static(obj, "设备未连接");
        }
        {
            lv_obj_t *obj = lv_label_create(parent_obj);
            lv_obj_set_pos(obj, 86, 84);
            lv_obj_set_size(obj, 238, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_label_set_text_static(obj, "当前设备名  FocusTimer");
        }
    }
    
    tick_screen_data_sync();
}

void tick_screen_data_sync() {
}

void create_screen_vocabulary() {
    lv_obj_t *obj = lv_obj_create(0);
    objects.vocabulary = obj;
    lv_obj_set_pos(obj, 0, 0);
    lv_obj_set_size(obj, 384, 168);
    lv_obj_add_event_cb(obj, action_vocabulary_scr, LV_EVENT_SCREEN_LOAD_START, (void *)0);
    lv_obj_add_event_cb(obj, action_vocabulary_scr, LV_EVENT_SCREEN_UNLOAD_START, (void *)0);
    add_style_screen_style_dark(obj);
    {
        lv_obj_t *parent_obj = obj;
        {
            // vocabulary_back_to_main_btn
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.vocabulary_back_to_main_btn = obj;
            lv_obj_set_pos(obj, 4, 4);
            lv_obj_set_size(obj, 30, 30);
            lv_obj_add_event_cb(obj, action_back_to_main_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            add_style_btn_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, -1, -2);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "<");
                }
            }
        }
        {
            // vocabulary_scr_progress_label (进度: 1/20)
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.vocabulary_scr_progress_label = obj;
            lv_obj_set_pos(obj, 150, 6);
            lv_obj_set_size(obj, 80, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "0/0");
        }
        {
            // vocabulary_scr_count_label (新词:1200)
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.vocabulary_scr_count_label = obj;
            lv_obj_set_pos(obj, 280, 6);
            lv_obj_set_size(obj, 100, LV_SIZE_CONTENT);
            add_style_label_style(obj);
            lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "新词:0");
        }
        {
            // vocabulary_scr_word_label (单词)
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.vocabulary_scr_word_label = obj;
            lv_obj_set_pos(obj, 0, 28);
            lv_obj_set_size(obj, 384, 43);
            add_style_label_style(obj);
            lv_obj_set_style_text_font(obj, &ui_font_roboto_condensed_3_40, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_text_static(obj, "Loading...");
        }
        {
            // vocabulary_scr_phonetic_label (音标)
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.vocabulary_scr_phonetic_label = obj;
            lv_obj_set_pos(obj, 0, 70);
            lv_obj_set_size(obj, 384, 23);
            add_style_label_style(obj);
            lv_obj_set_style_text_font(obj, &ui_font_ipa_20, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_long_mode(obj, LV_LABEL_LONG_DOT);
            lv_label_set_text_static(obj, "");
        }
        {
            // vocabulary_scr_meaning_label (释义 - 中键翻转)
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.vocabulary_scr_meaning_label = obj;
            lv_obj_set_pos(obj, 12, 92);
            lv_obj_set_size(obj, 360, 24);
            add_style_label_style(obj);
            lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_long_mode(obj, LV_LABEL_LONG_DOT);
            lv_label_set_text_static(obj, "按中键显示释义");
        }
        {
            // vocabulary_scr_example_label (例句)
            lv_obj_t *obj = lv_label_create(parent_obj);
            objects.vocabulary_scr_example_label = obj;
            lv_obj_set_pos(obj, 12, 114);
            lv_obj_set_size(obj, 360, 19);
            add_style_label_style(obj);
            lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_label_set_long_mode(obj, LV_LABEL_LONG_DOT);
            lv_label_set_text_static(obj, "");
        }
        {
            // vocabulary_scr_unknown_btn (不认识)
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.vocabulary_scr_unknown_btn = obj;
            lv_obj_set_pos(obj, 18, 138);
            lv_obj_set_size(obj, 80, 28);
            lv_obj_add_event_cb(obj, action_vocabulary_scr_unknown_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            add_style_btn_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, 0, -2);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "不认识");
                }
            }
        }
        {
            // vocabulary_scr_known_btn (认识)
            lv_obj_t *obj = lv_button_create(parent_obj);
            objects.vocabulary_scr_known_btn = obj;
            lv_obj_set_pos(obj, 286, 138);
            lv_obj_set_size(obj, 80, 28);
            lv_obj_add_event_cb(obj, action_vocabulary_scr_known_btn, LV_EVENT_SHORT_CLICKED, (void *)0);
            add_style_btn_style(obj);
            {
                lv_obj_t *parent_obj = obj;
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    lv_obj_set_pos(obj, 0, -2);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    add_style_btn_label_style(obj);
                    lv_obj_set_style_align(obj, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_font(obj, &ui_font_siyuanheiti_16, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text_static(obj, "认识");
                }
            }
        }
    }

    tick_screen_vocabulary();
}

void tick_screen_vocabulary() {
}

typedef void (*tick_screen_func_t)();
tick_screen_func_t tick_screen_funcs[] = {
    tick_screen_start,
    tick_screen_main,
    tick_screen_sub_main,
    tick_screen_mp3,
    tick_screen_time_setting,
    tick_screen_pomodoro,
    tick_screen_message,
    tick_screen_power_setting,
    tick_screen_data_sync,
    tick_screen_vocabulary,
};
void tick_screen(int screen_index) {
    tick_screen_funcs[screen_index]();
}
void tick_screen_by_id(enum ScreensEnum screenId) {
    tick_screen_funcs[screenId - 1]();
}

//
// Fonts
//

ext_font_desc_t fonts[] = {
    { "siyuanheiti_20", &ui_font_siyuanheiti_20 },
    { "Roboto-Condensed-3_100", &ui_font_roboto_condensed_3_100 },
    { "Roboto-Condensed-3_40", &ui_font_roboto_condensed_3_40 },
    { "custom_symbol_solid_26", &ui_font_custom_symbol_solid_26 },
    { "custom_symbol_fa-pro_regular_26", &ui_font_custom_symbol_fa_pro_regular_26 },
    { "custom_symbol_fa-pro_regular_16", &ui_font_custom_symbol_fa_pro_regular_16 },
    { "siyuanheiti_16", &ui_font_siyuanheiti_16 },
    { "DynaPuff-Medium", &ui_font_dyna_puff_medium },
#if LV_FONT_MONTSERRAT_8
    { "MONTSERRAT_8", &lv_font_montserrat_8 },
#endif
#if LV_FONT_MONTSERRAT_10
    { "MONTSERRAT_10", &lv_font_montserrat_10 },
#endif
#if LV_FONT_MONTSERRAT_12
    { "MONTSERRAT_12", &lv_font_montserrat_12 },
#endif
#if LV_FONT_MONTSERRAT_14
    { "MONTSERRAT_14", &lv_font_montserrat_14 },
#endif
#if LV_FONT_MONTSERRAT_16
    { "MONTSERRAT_16", &lv_font_montserrat_16 },
#endif
#if LV_FONT_MONTSERRAT_18
    { "MONTSERRAT_18", &lv_font_montserrat_18 },
#endif
#if LV_FONT_MONTSERRAT_20
    { "MONTSERRAT_20", &lv_font_montserrat_20 },
#endif
#if LV_FONT_MONTSERRAT_22
    { "MONTSERRAT_22", &lv_font_montserrat_22 },
#endif
#if LV_FONT_MONTSERRAT_24
    { "MONTSERRAT_24", &lv_font_montserrat_24 },
#endif
#if LV_FONT_MONTSERRAT_26
    { "MONTSERRAT_26", &lv_font_montserrat_26 },
#endif
#if LV_FONT_MONTSERRAT_28
    { "MONTSERRAT_28", &lv_font_montserrat_28 },
#endif
#if LV_FONT_MONTSERRAT_30
    { "MONTSERRAT_30", &lv_font_montserrat_30 },
#endif
#if LV_FONT_MONTSERRAT_32
    { "MONTSERRAT_32", &lv_font_montserrat_32 },
#endif
#if LV_FONT_MONTSERRAT_34
    { "MONTSERRAT_34", &lv_font_montserrat_34 },
#endif
#if LV_FONT_MONTSERRAT_36
    { "MONTSERRAT_36", &lv_font_montserrat_36 },
#endif
#if LV_FONT_MONTSERRAT_38
    { "MONTSERRAT_38", &lv_font_montserrat_38 },
#endif
#if LV_FONT_MONTSERRAT_40
    { "MONTSERRAT_40", &lv_font_montserrat_40 },
#endif
#if LV_FONT_MONTSERRAT_42
    { "MONTSERRAT_42", &lv_font_montserrat_42 },
#endif
#if LV_FONT_MONTSERRAT_44
    { "MONTSERRAT_44", &lv_font_montserrat_44 },
#endif
#if LV_FONT_MONTSERRAT_46
    { "MONTSERRAT_46", &lv_font_montserrat_46 },
#endif
#if LV_FONT_MONTSERRAT_48
    { "MONTSERRAT_48", &lv_font_montserrat_48 },
#endif
};

//
// Color themes
//

uint32_t active_theme_index = 0;

//
//
//

void create_screens() {

// Set default LVGL theme
    lv_display_t *dispp = lv_display_get_default();
    lv_theme_t *theme = lv_theme_default_init(dispp, lv_palette_main(LV_PALETTE_BLUE), lv_palette_main(LV_PALETTE_RED), false, LV_FONT_DEFAULT);
    lv_display_set_theme(dispp, theme);
    
    // Initialize screens
    // Create screens
    create_screen_start();
    create_screen_main();
    create_screen_sub_main();
    create_screen_mp3();
    create_screen_time_setting();
    create_screen_pomodoro();
    create_screen_message();
    create_screen_power_setting();
    create_screen_data_sync();
    create_screen_vocabulary();
}