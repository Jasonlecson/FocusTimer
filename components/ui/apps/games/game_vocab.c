#include "game_zone_priv.h"

#include <stdio.h>
#include <string.h>

#include "esp_random.h"
#include "fonts.h"
#include "lvgl.h"
#include "cet6_vocabulary.h"

/* ========== 游戏 4：单词四选一 ========== */

#define QZ_OPT_COUNT 4
#define QZ_OPT_W 180
#define QZ_OPT_H 30
#define QZ_NEXT_TICKS 60

static lv_obj_t *s_qz_tile[QZ_OPT_COUNT];
static lv_obj_t *s_qz_lbl[QZ_OPT_COUNT];
static lv_obj_t *s_qz_word_lbl;
static lv_obj_t *s_qz_hud_lbl;
static lv_obj_t *s_qz_status_lbl;
static int s_qz_correct_slot;
static int s_qz_sel;
static bool s_qz_answered;
static int s_qz_answer_ticks;
static int s_qz_score;
static int s_qz_total;
static int s_qz_qnum;

static void vocab_update_hud(void)
{
    char buf[64];
    snprintf(buf, sizeof(buf), "第 %d 题  答对 %d/%d", s_qz_qnum, s_qz_score, s_qz_total);
    lv_label_set_text(s_qz_hud_lbl, buf);
}

static void vocab_refresh_tiles(void)
{
    for (int i = 0; i < QZ_OPT_COUNT; i++)
    {
        bool inverted = false;
        int border_w = 2;
        if (s_qz_answered)
        {
            if (i == s_qz_correct_slot)
            {
                inverted = true;
            }
            else if (i == s_qz_sel)
            {
                border_w = 4;
            }
        }
        else if (i == s_qz_sel)
        {
            inverted = true;
        }
        set_tile_inverted(s_qz_tile[i], s_qz_lbl[i], inverted);
        lv_obj_set_style_border_width(s_qz_tile[i], border_w, 0);
    }
}

static void vocab_next_question(void)
{
    uint32_t target = esp_random() % CET6_WORD_COUNT;
    const word_entry_t *w = cet6_get_word_by_index(target);
    if (w == NULL || w->meaning == NULL)
    {
        return;
    }

    uint32_t chosen[QZ_OPT_COUNT];
    int n = 0;
    chosen[n++] = target;
    for (int guard = 0; guard < 200 && n < QZ_OPT_COUNT; guard++)
    {
        uint32_t cand = esp_random() % CET6_WORD_COUNT;
        const word_entry_t *cw = cet6_get_word_by_index(cand);
        if (cw == NULL || cw->meaning == NULL)
        {
            continue;
        }
        bool dup = false;
        for (int k = 0; k < n; k++)
        {
            if (chosen[k] == cand)
            {
                dup = true;
                break;
            }
            const word_entry_t *kw = cet6_get_word_by_index(chosen[k]);
            if (kw != NULL && kw->meaning != NULL && strcmp(kw->meaning, cw->meaning) == 0)
            {
                dup = true;
                break;
            }
        }
        if (!dup)
        {
            chosen[n++] = cand;
        }
    }
    if (n < QZ_OPT_COUNT)
    {
        return;
    }

    s_qz_correct_slot = (int)(esp_random() % QZ_OPT_COUNT);
    int d = 1;
    for (int slot = 0; slot < QZ_OPT_COUNT; slot++)
    {
        uint32_t idx = (slot == s_qz_correct_slot) ? target : chosen[d++];
        const word_entry_t *ow = cet6_get_word_by_index(idx);
        lv_label_set_text(s_qz_lbl[slot], ow->meaning);
    }
    lv_label_set_text(s_qz_word_lbl, w->word);

    s_qz_sel = 0;
    s_qz_answered = false;
    s_qz_answer_ticks = 0;
    s_qz_qnum++;
    lv_label_set_text(s_qz_status_lbl, "左右选择  中键确认  长按返回");
    vocab_update_hud();
    vocab_refresh_tiles();
}

static void vocab_tick(lv_timer_t *t)
{
    (void)t;
    if (!s_qz_answered)
    {
        return;
    }
    if (s_qz_answer_ticks > 0)
    {
        s_qz_answer_ticks--;
    }
    if (s_qz_answer_ticks == 0)
    {
        vocab_next_question();
    }
}

void vocab_setup(void)
{
    s_qz_hud_lbl = make_label(s_stage_root, 6, 2, 250, 18, &ui_font_siyuanheiti_16, COLOR_BLACK, "第 1 题  答对 0/0");
    lv_obj_set_style_text_align(s_qz_hud_lbl, LV_TEXT_ALIGN_LEFT, 0);
    {
        lv_obj_t *hint = make_label(s_stage_root, 250, 2, 128, 18, &ui_font_siyuanheiti_16, COLOR_BLACK, "长按返回");
        lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_RIGHT, 0);
    }
    make_hline(s_stage_root, 20);
    s_qz_word_lbl = make_label(s_stage_root, 0, 22, SCR_W, 40, &ui_font_roboto_condensed_3_40, COLOR_BLACK, "...");

    const int xs[2] = {8, 196};
    const int ys[2] = {66, 100};
    for (int i = 0; i < QZ_OPT_COUNT; i++)
    {
        int col = i % 2;
        int row = i / 2;
        s_qz_tile[i] = make_tile(s_stage_root, xs[col], ys[row], QZ_OPT_W, QZ_OPT_H);
        lv_obj_t *lbl = lv_label_create(s_qz_tile[i]);
        lv_obj_set_size(lbl, QZ_OPT_W - 8, 24);
        lv_obj_set_style_text_font(lbl, &ui_font_siyuanheiti_16, 0);
        lv_obj_set_style_text_color(lbl, lv_color_hex(COLOR_BLACK), 0);
        lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
        lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
        lv_label_set_text(lbl, "");
        lv_obj_center(lbl);
        s_qz_lbl[i] = lbl;
    }

    s_qz_status_lbl = make_label(s_stage_root, 0, 136, SCR_W, 24, &ui_font_siyuanheiti_16, COLOR_BLACK,
                                 "左右选择  中键确认  长按返回");

    s_qz_correct_slot = 0;
    s_qz_sel = 0;
    s_qz_answered = false;
    s_qz_answer_ticks = 0;
    s_qz_score = 0;
    s_qz_total = 0;
    s_qz_qnum = 0;

    vocab_next_question();

    s_timer = lv_timer_create(vocab_tick, 33, NULL);
}

void vocab_left(void)
{
    if (s_qz_answered)
    {
        return;
    }
    s_qz_sel = (s_qz_sel + QZ_OPT_COUNT - 1) % QZ_OPT_COUNT;
    vocab_refresh_tiles();
}

void vocab_right(void)
{
    if (s_qz_answered)
    {
        return;
    }
    s_qz_sel = (s_qz_sel + 1) % QZ_OPT_COUNT;
    vocab_refresh_tiles();
}

void vocab_center(void)
{
    if (s_qz_answered)
    {
        /* 已作答时再按中键：直接下一题，不必等倒计时 */
        vocab_next_question();
        return;
    }
    s_qz_answered = true;
    s_qz_total++;
    if (s_qz_sel == s_qz_correct_slot)
    {
        s_qz_score++;
        lv_label_set_text(s_qz_status_lbl, "回答正确!");
    }
    else
    {
        lv_label_set_text(s_qz_status_lbl, "回答错误! 正确答案已标出");
    }
    s_qz_answer_ticks = QZ_NEXT_TICKS;
    vocab_update_hud();
    vocab_refresh_tiles();
}
