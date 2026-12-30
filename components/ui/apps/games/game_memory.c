#include "game_zone_priv.h"

#include <stdio.h>
#include <string.h>

#include "esp_random.h"
#include "fonts.h"
#include "lvgl.h"

/* ========== 游戏 3：记忆翻牌 ========== */

#define MEM_COLS 4
#define MEM_ROWS 3
#define MEM_COUNT (MEM_COLS * MEM_ROWS)
#define MEM_CARD_W 80
#define MEM_CARD_H 36
#define MEM_X0 20
#define MEM_Y0 24
#define MEM_STEP_X 88
#define MEM_STEP_Y 40
#define MEM_MISMATCH_TICKS 18

static lv_obj_t *s_mem_card[MEM_COUNT];
static lv_obj_t *s_mem_lbl[MEM_COUNT];
static lv_obj_t *s_mem_cursor;
static lv_obj_t *s_mem_hud;

static uint8_t s_mem_val[MEM_COUNT];
static uint8_t s_mem_state[MEM_COUNT]; /* 0=背面 1=翻开 2=已配对 */
static int s_mem_cur;
static int s_mem_first;
static int s_mem_second;
static int s_mem_wait;
static int s_mem_moves;
static int s_mem_pairs;

static void memory_card_pos(int idx, int *x, int *y)
{
    *x = MEM_X0 + (idx % MEM_COLS) * MEM_STEP_X;
    *y = MEM_Y0 + (idx / MEM_COLS) * MEM_STEP_Y;
}

static void memory_update_hud(bool solved)
{
    char buf[64];
    if (solved)
    {
        snprintf(buf, sizeof(buf), "全部配对! 步数: %d  中键重来", s_mem_moves);
    }
    else
    {
        snprintf(buf, sizeof(buf), "步数: %d  配对: %d/6", s_mem_moves, s_mem_pairs);
    }
    lv_label_set_text(s_mem_hud, buf);
}

static void memory_refresh_cards(void)
{
    for (int i = 0; i < MEM_COUNT; i++)
    {
        bool up = s_mem_state[i] != 0;
        lv_obj_set_style_bg_color(s_mem_card[i], lv_color_hex(up ? COLOR_BLACK : COLOR_WHITE), 0);
        lv_obj_set_style_border_width(s_mem_card[i], (s_mem_state[i] == 2) ? 0 : 2, 0);
        lv_obj_set_style_text_color(s_mem_lbl[i], lv_color_hex(up ? COLOR_WHITE : COLOR_BLACK), 0);
        char txt[2] = {(char)('A' + s_mem_val[i]), '\0'};
        lv_label_set_text(s_mem_lbl[i], up ? txt : "?");
    }

    int x, y;
    memory_card_pos(s_mem_cur, &x, &y);
    lv_obj_set_pos(s_mem_cursor, x - 3, y - 3);
}

static void memory_tick(lv_timer_t *t)
{
    (void)t;
    if (s_mem_wait <= 0)
    {
        return;
    }
    s_mem_wait--;
    if (s_mem_wait == 0 && s_mem_first >= 0 && s_mem_second >= 0)
    {
        s_mem_state[s_mem_first] = 0;
        s_mem_state[s_mem_second] = 0;
        s_mem_first = -1;
        s_mem_second = -1;
        memory_refresh_cards();
    }
}

static void memory_move(int delta)
{
    if (s_mem_pairs >= MEM_COUNT / 2 || s_mem_wait > 0)
    {
        return;
    }
    s_mem_cur = (s_mem_cur + delta + MEM_COUNT) % MEM_COUNT;
    int x, y;
    memory_card_pos(s_mem_cur, &x, &y);
    lv_obj_set_pos(s_mem_cursor, x - 3, y - 3);
}

void memory_center(void)
{
    if (s_mem_pairs >= MEM_COUNT / 2)
    {
        enter_game(VIEW_MEMORY);
        return;
    }
    if (s_mem_wait > 0 || s_mem_state[s_mem_cur] != 0)
    {
        return;
    }

    s_mem_state[s_mem_cur] = 1;
    if (s_mem_first < 0)
    {
        s_mem_first = s_mem_cur;
        memory_refresh_cards();
        return;
    }

    s_mem_second = s_mem_cur;
    s_mem_moves++;
    if (s_mem_val[s_mem_first] == s_mem_val[s_mem_second])
    {
        s_mem_state[s_mem_first] = 2;
        s_mem_state[s_mem_second] = 2;
        s_mem_pairs++;
        s_mem_first = -1;
        s_mem_second = -1;
        bool solved = (s_mem_pairs >= MEM_COUNT / 2);
        if (solved)
        {
            lv_obj_add_flag(s_mem_cursor, LV_OBJ_FLAG_HIDDEN);
        }
        memory_update_hud(solved);
    }
    else
    {
        s_mem_wait = MEM_MISMATCH_TICKS;
        memory_update_hud(false);
    }
    memory_refresh_cards();
}

void memory_setup(void)
{
    for (int i = 0; i < MEM_COUNT; i++)
    {
        s_mem_val[i] = (uint8_t)(i / 2);
    }
    for (int i = MEM_COUNT - 1; i > 0; i--)
    {
        int j = (int)(esp_random() % (uint32_t)(i + 1));
        uint8_t tmp = s_mem_val[i];
        s_mem_val[i] = s_mem_val[j];
        s_mem_val[j] = tmp;
    }

    for (int i = 0; i < MEM_COUNT; i++)
    {
        s_mem_state[i] = 0;
        int x, y;
        memory_card_pos(i, &x, &y);
        s_mem_card[i] = make_tile(s_stage_root, x, y, MEM_CARD_W, MEM_CARD_H);
        lv_obj_t *lbl = lv_label_create(s_mem_card[i]);
        lv_obj_set_style_text_font(lbl, &ui_font_siyuanheiti_20, 0);
        lv_obj_set_style_text_color(lbl, lv_color_hex(COLOR_BLACK), 0);
        lv_label_set_text(lbl, "?");
        lv_obj_center(lbl);
        s_mem_lbl[i] = lbl;
    }

    s_mem_cursor = lv_obj_create(s_stage_root);
    lv_obj_remove_style_all(s_mem_cursor);
    lv_obj_set_size(s_mem_cursor, MEM_CARD_W + 6, MEM_CARD_H + 6);
    lv_obj_remove_flag(s_mem_cursor, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(s_mem_cursor, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(s_mem_cursor, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(s_mem_cursor, lv_color_hex(COLOR_BLACK), 0);
    lv_obj_set_style_border_width(s_mem_cursor, 3, 0);
    lv_obj_set_style_radius(s_mem_cursor, 6, 0);

    make_hline(s_stage_root, 20);
    s_mem_hud = make_label(s_stage_root, 6, 2, 250, 18, &ui_font_siyuanheiti_16, COLOR_BLACK, "步数: 0  配对: 0/6");
    lv_obj_set_style_text_align(s_mem_hud, LV_TEXT_ALIGN_LEFT, 0);
    {
        lv_obj_t *hint = make_label(s_stage_root, 250, 2, 128, 18, &ui_font_siyuanheiti_16, COLOR_BLACK, "长按返回");
        lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_RIGHT, 0);
    }
    make_label(s_stage_root, 0, 148, SCR_W, 18, &ui_font_siyuanheiti_16, COLOR_BLACK,
               "左右选牌  中键翻开");

    s_mem_cur = 0;
    s_mem_first = -1;
    s_mem_second = -1;
    s_mem_wait = 0;
    s_mem_moves = 0;
    s_mem_pairs = 0;

    memory_refresh_cards();

    s_timer = lv_timer_create(memory_tick, 33, NULL);
}

void memory_left(void)
{
    memory_move(-1);
}

void memory_right(void)
{
    memory_move(1);
}

