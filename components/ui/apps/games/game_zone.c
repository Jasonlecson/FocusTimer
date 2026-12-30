/**
 * @file game_zone.c
 * @brief 游戏专区：打砖块 / Flappy Bird / 记忆翻牌 / 单词四选一 / 迷宫
 *
 * 只占用 1 个独立 LVGL 屏幕，四种游戏在屏幕内通过状态与动态控件切换。
 * 输入统一由 lvgl_indev 回调驱动：
 *   - 左/右键：选择或移动（按住会自动连发）
 *   - 中键短按：确认/跳跃/发球/翻牌
 *   - 中键长按：退出游戏专区，回到二级菜单图标页
 * 所有回调都在 LVGL 任务上下文中执行，此时 lvgl_api_lock 已被持有，不能再次加锁。
 */

#include "game_zone.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "lvgl.h"
#include "lvgl_user.h"
#include "screens.h"
#include "styles.h"
#include "game_zone_priv.h"

static const char *TAG = "game_zone";

/* ========== 公共状态 ========== */

static lv_obj_t *s_screen = NULL;
lv_obj_t *s_stage_root = NULL;
lv_timer_t *s_timer = NULL;
static game_view_t s_view = VIEW_BREAKOUT;

/* ========== 基础控件辅助 ========== */

lv_obj_t *make_root(lv_obj_t *parent)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, 0, 0);
    lv_obj_set_size(o, SCR_W, SCR_H);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    return o;
}

lv_obj_t *make_rect(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(o, lv_color_hex(COLOR_BLACK), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_radius(o, 0, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    return o;
}

lv_obj_t *make_tile(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(o, lv_color_hex(COLOR_WHITE), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(o, lv_color_hex(COLOR_BLACK), 0);
    lv_obj_set_style_border_width(o, 2, 0);
    lv_obj_set_style_radius(o, 4, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    return o;
}

lv_obj_t *make_label(lv_obj_t *parent, int x, int y, int w, int h,
                            const lv_font_t *font, uint32_t color, const char *text)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_pos(l, x, y);
    lv_obj_set_size(l, w, h);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(l, text);
    return l;
}

void make_hline(lv_obj_t *parent, int y)
{
    make_rect(parent, 0, y, SCR_W, 1);
}

void make_msg_card(lv_obj_t *parent, game_msg_t *msg, int y)
{
    msg->card = make_tile(parent, 42, y, 300, 36);
    msg->label = make_label(msg->card, 4, 6, 292, 24, &ui_font_siyuanheiti_16, COLOR_BLACK, "");
}

void game_msg_set(game_msg_t *msg, const char *text)
{
    if (msg == NULL || msg->card == NULL || msg->label == NULL)
    {
        return;
    }
    if (text == NULL || text[0] == '\0')
    {
        lv_obj_add_flag(msg->card, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(msg->label, "");
        return;
    }
    lv_label_set_text(msg->label, text);
    lv_obj_remove_flag(msg->card, LV_OBJ_FLAG_HIDDEN);
}

void set_tile_inverted(lv_obj_t *tile, lv_obj_t *label, bool inverted)
{
    lv_obj_set_style_bg_color(tile, lv_color_hex(inverted ? COLOR_BLACK : COLOR_WHITE), 0);
    if (label != NULL)
    {
        lv_obj_set_style_text_color(label, lv_color_hex(inverted ? COLOR_WHITE : COLOR_BLACK), 0);
    }
}

static void stop_timer(void)
{
    if (s_timer != NULL)
    {
        lv_timer_delete(s_timer);
        s_timer = NULL;
    }
}

/* ========== 游戏入口与路由 ========== */

void enter_game(game_view_t view);


static void ensure_screen(void)
{
    if (s_screen != NULL)
    {
        return;
    }

    s_screen = lv_obj_create(0);
    lv_obj_set_pos(s_screen, 0, 0);
    lv_obj_set_size(s_screen, SCR_W, SCR_H);
    add_style_screen_style_dark(s_screen);

    s_stage_root = make_root(s_screen);
}

void enter_game(game_view_t view)
{
    stop_timer();
    lv_obj_clean(s_stage_root);
    s_view = view;

    ESP_LOGI(TAG, "enter game %d", (int)view);

    switch (view)
    {
        case VIEW_BREAKOUT:
            breakout_setup();
            break;
        case VIEW_FLAPPY:
            flappy_setup();
            break;
        case VIEW_MEMORY:
            memory_setup();
            break;
        case VIEW_VOCAB:
            vocab_setup();
            break;
        case VIEW_MAZE:
            maze_setup();
            break;
        default:
            break;
    }
}

void game_zone_leave(void)
{
    stop_timer();
    if (s_stage_root != NULL)
    {
        lv_obj_clean(s_stage_root);
    }
    lvgl_user_set_game_mode(false);
}

void game_zone_handle_left(void)
{
    switch (s_view)
    {
        case VIEW_BREAKOUT:
            breakout_left();
            break;
        case VIEW_FLAPPY:
            flappy_left();
            break;
        case VIEW_MEMORY:
            memory_left();
            break;
        case VIEW_VOCAB:
            vocab_left();
            break;
        case VIEW_MAZE:
            maze_left();
            break;
        default:
            break;
    }
}

void game_zone_handle_right(void)
{
    switch (s_view)
    {
        case VIEW_BREAKOUT:
            breakout_right();
            break;
        case VIEW_FLAPPY:
            flappy_right();
            break;
        case VIEW_MEMORY:
            memory_right();
            break;
        case VIEW_VOCAB:
            vocab_right();
            break;
        case VIEW_MAZE:
            maze_right();
            break;
        default:
            break;
    }
}

void game_zone_handle_center(void)
{
    switch (s_view)
    {
        case VIEW_BREAKOUT:
            breakout_center();
            break;
        case VIEW_FLAPPY:
            flappy_center();
            break;
        case VIEW_MEMORY:
            memory_center();
            break;
        case VIEW_VOCAB:
            vocab_center();
            break;
        case VIEW_MAZE:
            maze_center();
            break;
        default:
            break;
    }
}

lv_obj_t *game_zone_get_screen(void)
{
    return s_screen;
}

void game_zone_open(int game_index)
{
    if (game_index < 0 || game_index > 4)
    {
        game_index = 0;
    }

    ensure_screen();
    stop_timer();
    lv_obj_clean(s_stage_root);
    lvgl_user_set_game_mode(true);
    enter_game((game_view_t)game_index);
}

