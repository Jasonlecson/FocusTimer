#include "game_zone_priv.h"

#include <stdio.h>
#include <string.h>

#include "esp_random.h"
#include "fonts.h"
#include "lvgl.h"

/* ========== 游戏 2：Flappy Bird ========== */

#define FL_PIPE_N 2
#define FL_PIPE_W 26
#define FL_GAP 56
#define FL_GROUND_Y 148
#define FL_BIRD_X 64
#define FL_BIRD_W 14
#define FL_BIRD_H 10
#define FL_PIPE_SPACING 184
/* 物理量用 1/64 像素定点，按 33ms tick 换算自原 50ms 手感 */
#define FL_FP_SHIFT 6
#define FL_FP_ONE (1 << FL_FP_SHIFT)
#define FL_PIPE_SPEED_FP 85   /* 原 2px/50ms → 约 1.33px/33ms */
#define FL_GRAVITY_FP 42      /* 原 1px/50ms → 约 0.66px/33ms */
#define FL_FLAP_VY_FP (-296)  /* 原 -7px/50ms → 约 -4.62px/33ms */
#define FL_MAX_VY_FP 253      /* 原 6px/50ms → 约 3.95px/33ms */
#define FL_TICK_MS 33

enum
{
    FL_READY = 0,
    FL_PLAYING,
    FL_OVER,
};

static lv_obj_t *s_fl_bird;
static lv_obj_t *s_fl_pipe_top[FL_PIPE_N];
static lv_obj_t *s_fl_pipe_bot[FL_PIPE_N];
static lv_obj_t *s_fl_score_lbl;
static game_msg_t s_fl_msg;
static int s_fl_bird_y;  /* 1/64 像素 */
static int s_fl_vy;      /* 1/64 像素 / tick */
static int s_fl_x[FL_PIPE_N];
static int s_fl_gapy[FL_PIPE_N];
static bool s_fl_passed[FL_PIPE_N];
static int s_fl_score;
static int s_fl_state;

static int flappy_random_gap(void)
{
    const int lo = 20;
    const int hi = FL_GROUND_Y - FL_GAP - 14;
    return lo + (int)(esp_random() % (uint32_t)(hi - lo + 1));
}

static void flappy_apply_pipe(int i)
{
    int x = s_fl_x[i] >> FL_FP_SHIFT;
    lv_obj_set_pos(s_fl_pipe_top[i], x, 0);
    lv_obj_set_size(s_fl_pipe_top[i], FL_PIPE_W, s_fl_gapy[i]);
    lv_obj_set_pos(s_fl_pipe_bot[i], x, s_fl_gapy[i] + FL_GAP);
    lv_obj_set_size(s_fl_pipe_bot[i], FL_PIPE_W, FL_GROUND_Y - (s_fl_gapy[i] + FL_GAP));
}

static void flappy_update_score(void)
{
    char buf[32];
    snprintf(buf, sizeof(buf), "分数: %d", s_fl_score);
    lv_label_set_text(s_fl_score_lbl, buf);
}

static void flappy_tick(lv_timer_t *t)
{
    (void)t;
    if (s_fl_state != FL_PLAYING)
    {
        return;
    }

    s_fl_vy += FL_GRAVITY_FP;
    if (s_fl_vy > FL_MAX_VY_FP)
    {
        s_fl_vy = FL_MAX_VY_FP;
    }
    s_fl_bird_y += s_fl_vy;
    if (s_fl_bird_y < 0)
    {
        s_fl_bird_y = 0;
    }

    int bird_y_px = s_fl_bird_y >> FL_FP_SHIFT;
    bool dead = false;
    for (int i = 0; i < FL_PIPE_N; i++)
    {
        s_fl_x[i] -= FL_PIPE_SPEED_FP;
        if ((s_fl_x[i] >> FL_FP_SHIFT) + FL_PIPE_W < 0)
        {
            int other = 1 - i;
            s_fl_x[i] = s_fl_x[other] + FL_PIPE_SPACING * FL_FP_ONE;
            s_fl_gapy[i] = flappy_random_gap();
            s_fl_passed[i] = false;
        }
        flappy_apply_pipe(i);

        int pipe_x = s_fl_x[i] >> FL_FP_SHIFT;
        if (!s_fl_passed[i] && pipe_x + FL_PIPE_W < FL_BIRD_X)
        {
            s_fl_passed[i] = true;
            s_fl_score++;
            flappy_update_score();
        }

        /* 小鸟 14x10 与上下管道相交 */
        bool x_overlap = (FL_BIRD_X + FL_BIRD_W > pipe_x) && (FL_BIRD_X < pipe_x + FL_PIPE_W);
        if (x_overlap)
        {
            if (bird_y_px < s_fl_gapy[i])
            {
                dead = true;
            }
            if (bird_y_px + FL_BIRD_H > s_fl_gapy[i] + FL_GAP)
            {
                dead = true;
            }
        }
    }

    if (bird_y_px + FL_BIRD_H >= FL_GROUND_Y)
    {
        s_fl_bird_y = (FL_GROUND_Y - FL_BIRD_H) << FL_FP_SHIFT;
        bird_y_px = FL_GROUND_Y - FL_BIRD_H;
        dead = true;
    }

    lv_obj_set_pos(s_fl_bird, FL_BIRD_X, bird_y_px);

    if (dead)
    {
        s_fl_state = FL_OVER;
        char buf[64];
        snprintf(buf, sizeof(buf), "结束! 分数: %d  中键重来", s_fl_score);
        game_msg_set(&s_fl_msg, buf);
    }
}

void flappy_setup(void)
{
    {
        lv_obj_t *title = make_label(s_stage_root, 6, 2, 80, 18, &ui_font_siyuanheiti_16, COLOR_BLACK, "小鸟");
        lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_LEFT, 0);
        lv_obj_t *hint = make_label(s_stage_root, 250, 2, 128, 18, &ui_font_siyuanheiti_16, COLOR_BLACK, "长按返回");
        lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_RIGHT, 0);
    }
    make_hline(s_stage_root, 20);
    make_rect(s_stage_root, 0, FL_GROUND_Y, SCR_W, 2);

    s_fl_score = 0;
    s_fl_state = FL_READY;
    s_fl_bird_y = 60 << FL_FP_SHIFT;
    s_fl_vy = 0;

    s_fl_x[0] = 300 << FL_FP_SHIFT;
    s_fl_x[1] = (300 + FL_PIPE_SPACING) << FL_FP_SHIFT;
    for (int i = 0; i < FL_PIPE_N; i++)
    {
        s_fl_gapy[i] = flappy_random_gap();
        s_fl_passed[i] = false;
        s_fl_pipe_top[i] = make_rect(s_stage_root, s_fl_x[i], 0, FL_PIPE_W, s_fl_gapy[i]);
        s_fl_pipe_bot[i] = make_rect(s_stage_root, s_fl_x[i], s_fl_gapy[i] + FL_GAP, FL_PIPE_W, 10);
        flappy_apply_pipe(i);
    }

    s_fl_bird = make_rect(s_stage_root, FL_BIRD_X, s_fl_bird_y, FL_BIRD_W, FL_BIRD_H);

    s_fl_score_lbl = make_label(s_stage_root, 90, 2, 150, 18, &ui_font_siyuanheiti_16, COLOR_BLACK, "分数: 0");
    make_msg_card(s_stage_root, &s_fl_msg, 70);
    game_msg_set(&s_fl_msg, "中键开始 / 跳跃");

    s_timer = lv_timer_create(flappy_tick, FL_TICK_MS, NULL);
}

void flappy_left(void)
{
}

void flappy_right(void)
{
}

void flappy_center(void)
{
    if (s_fl_state == FL_READY)
    {
        s_fl_state = FL_PLAYING;
        s_fl_vy = FL_FLAP_VY_FP;
        game_msg_set(&s_fl_msg, "");
    }
    else if (s_fl_state == FL_PLAYING)
    {
        /* 立即上移，不等下一个物理 tick，按键反馈更跟手 */
        s_fl_vy = FL_FLAP_VY_FP;
        s_fl_bird_y += s_fl_vy;
        if (s_fl_bird_y < 0)
        {
            s_fl_bird_y = 0;
        }
        lv_obj_set_pos(s_fl_bird, FL_BIRD_X, s_fl_bird_y >> FL_FP_SHIFT);
    }
    else
    {
        enter_game(VIEW_FLAPPY);
    }
}

