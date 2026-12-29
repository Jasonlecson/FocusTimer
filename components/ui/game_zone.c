/**
 * @file game_zone.c
 * @brief 游戏专区：打砖块 / Flappy Bird / 记忆翻牌 / 单词四选一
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

#include "cet6_vocabulary.h"
#include "esp_log.h"
#include "esp_random.h"
#include "fonts.h"
#include "lvgl.h"
#include "lvgl_indev.h"
#include "screens.h"
#include "styles.h"

static const char *TAG = "game_zone";

#define SCR_W 384
#define SCR_H 168

#define COLOR_BLACK 0xff000000U
#define COLOR_WHITE 0xffffffffU

typedef enum
{
    VIEW_BREAKOUT = 0,
    VIEW_FLAPPY,
    VIEW_MEMORY,
    VIEW_VOCAB,
} game_view_t;

/* ========== 公共状态 ========== */

static lv_obj_t *s_screen = NULL;
static lv_obj_t *s_stage_root = NULL;
static lv_timer_t *s_timer = NULL;
static game_view_t s_view = VIEW_BREAKOUT;

/* ========== 基础控件辅助 ========== */

static lv_obj_t *make_root(lv_obj_t *parent)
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

static lv_obj_t *make_rect(lv_obj_t *parent, int x, int y, int w, int h)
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

static lv_obj_t *make_tile(lv_obj_t *parent, int x, int y, int w, int h)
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
    lv_obj_set_style_radius(o, 0, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    return o;
}

static lv_obj_t *make_label(lv_obj_t *parent, int x, int y, int w, int h,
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

static void set_tile_inverted(lv_obj_t *tile, lv_obj_t *label, bool inverted)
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

static void enter_game(game_view_t view);
static void leave_game_zone(void);

static void breakout_setup(void);
static void breakout_left(void);
static void breakout_right(void);
static void breakout_center(void);

static void flappy_setup(void);
static void flappy_left(void);
static void flappy_right(void);
static void flappy_center(void);

static void memory_setup(void);
static void memory_left(void);
static void memory_right(void);
static void memory_center(void);

static void vocab_setup(void);
static void vocab_left(void);
static void vocab_right(void);
static void vocab_center(void);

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

static void enter_game(game_view_t view)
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
        default:
            break;
    }
}

static void leave_game_zone(void)
{
    stop_timer();
    lv_obj_clean(s_stage_root);

    lvgl_indev_register_short_press_cb(NULL);
    lvgl_indev_register_center_down_cb(NULL);
    lvgl_indev_register_long_press_cb(NULL);
    lvgl_indev_set_lr_action_screen(NULL, NULL, NULL);
    if (objects.sub_main != NULL)
    {
        lv_screen_load_anim(objects.sub_main, LV_SCREEN_LOAD_ANIM_MOVE_RIGHT, 150, 0, false);
    }
}

static void game_zone_left_cb(void)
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
        default:
            break;
    }
}

static void game_zone_right_cb(void)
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
        default:
            break;
    }
}

static void game_zone_center_cb(void)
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
        default:
            break;
    }
}

static void game_zone_long_cb(void)
{
    leave_game_zone();
}

void game_zone_open(int game_index)
{
    if (game_index < 0 || game_index > 3)
    {
        game_index = 0;
    }

    ensure_screen();
    stop_timer();
    lv_obj_clean(s_stage_root);

    lvgl_indev_register_long_press_cb(game_zone_long_cb);
    lvgl_indev_register_short_press_cb(NULL);
    /* 游戏操作对延迟敏感：中键按下即触发，不等松手 */
    lvgl_indev_register_center_down_cb(game_zone_center_cb);
    lvgl_indev_set_lr_action_screen(s_screen, game_zone_left_cb, game_zone_right_cb);

    enter_game((game_view_t)game_index);

    lv_screen_load_anim(s_screen, LV_SCREEN_LOAD_ANIM_OVER_LEFT, 150, 0, false);
}

/* ========== 游戏 1：打砖块 ========== */

#define BR_COLS 8
#define BR_ROWS 3
#define BR_BRICK_W 42
#define BR_BRICK_H 12
#define BR_BRICK_X0 8
#define BR_BRICK_STEP_X 46
#define BR_BRICK_Y0 24
#define BR_BRICK_STEP_Y 16
#define BR_PADDLE_W 48
#define BR_PADDLE_H 6
#define BR_PADDLE_Y 156
#define BR_BALL_SIZE 6
#define BR_BALL_SPEED 2
#define BR_FIELD_TOP 20

enum
{
    BR_READY = 0,
    BR_RUNNING,
    BR_PAUSED,
    BR_WON,
    BR_LOST,
};

static lv_obj_t *s_br_brick[BR_ROWS][BR_COLS];
static lv_obj_t *s_br_paddle;
static lv_obj_t *s_br_ball;
static lv_obj_t *s_br_score_lbl;
static lv_obj_t *s_br_msg_lbl;
static int s_br_paddle_x;
static int s_br_ball_x;
static int s_br_ball_y;
static int s_br_dx;
static int s_br_dy;
static int s_br_score;
static int s_br_left;
static int s_br_state;

static int br_clamp_int(int v, int lo, int hi)
{
    if (v < lo)
    {
        return lo;
    }
    if (v > hi)
    {
        return hi;
    }
    return v;
}

static void br_update_score(void)
{
    char buf[32];
    snprintf(buf, sizeof(buf), "分数: %d", s_br_score);
    lv_label_set_text(s_br_score_lbl, buf);
}

static void br_set_msg(const char *msg)
{
    lv_label_set_text(s_br_msg_lbl, msg);
}

static void br_set_paddle_x(int x)
{
    s_br_paddle_x = br_clamp_int(x, 0, SCR_W - BR_PADDLE_W);
    lv_obj_set_pos(s_br_paddle, s_br_paddle_x, BR_PADDLE_Y);

    if (s_br_state == BR_READY)
    {
        s_br_ball_x = s_br_paddle_x + BR_PADDLE_W / 2 - BR_BALL_SIZE / 2;
        lv_obj_set_pos(s_br_ball, s_br_ball_x, s_br_ball_y);
    }
}

static void breakout_tick(lv_timer_t *t)
{
    (void)t;
    if (s_br_state != BR_RUNNING)
    {
        return;
    }

    s_br_ball_x += s_br_dx;
    s_br_ball_y += s_br_dy;

    if (s_br_ball_x <= 0)
    {
        s_br_ball_x = 0;
        s_br_dx = -s_br_dx;
    }
    else if (s_br_ball_x + BR_BALL_SIZE >= SCR_W)
    {
        s_br_ball_x = SCR_W - BR_BALL_SIZE;
        s_br_dx = -s_br_dx;
    }
    if (s_br_ball_y <= BR_FIELD_TOP)
    {
        s_br_ball_y = BR_FIELD_TOP;
        s_br_dy = -s_br_dy;
    }

    /* 挡板碰撞 */
    if (s_br_dy > 0 &&
        s_br_ball_y + BR_BALL_SIZE >= BR_PADDLE_Y &&
        s_br_ball_y < BR_PADDLE_Y + BR_PADDLE_H &&
        s_br_ball_x + BR_BALL_SIZE > s_br_paddle_x &&
        s_br_ball_x < s_br_paddle_x + BR_PADDLE_W)
    {
        s_br_ball_y = BR_PADDLE_Y - BR_BALL_SIZE;
        s_br_dy = -BR_BALL_SPEED;
        int off = (s_br_ball_x + BR_BALL_SIZE / 2) - (s_br_paddle_x + BR_PADDLE_W / 2);
        int ndx = off / 8;
        ndx = br_clamp_int(ndx, -BR_BALL_SPEED, BR_BALL_SPEED);
        if (ndx == 0)
        {
            ndx = (off >= 0) ? 1 : -1;
        }
        s_br_dx = ndx;
    }

    /* 砖块碰撞（每 tick 最多打掉一块） */
    for (int r = 0; r < BR_ROWS && s_br_state == BR_RUNNING; r++)
    {
        for (int c = 0; c < BR_COLS; c++)
        {
            lv_obj_t *b = s_br_brick[r][c];
            if (b == NULL || lv_obj_has_flag(b, LV_OBJ_FLAG_HIDDEN))
            {
                continue;
            }
            int bx0 = BR_BRICK_X0 + c * BR_BRICK_STEP_X;
            int by0 = BR_BRICK_Y0 + r * BR_BRICK_STEP_Y;
            if (s_br_ball_x + BR_BALL_SIZE > bx0 && s_br_ball_x < bx0 + BR_BRICK_W &&
                s_br_ball_y + BR_BALL_SIZE > by0 && s_br_ball_y < by0 + BR_BRICK_H)
            {
                lv_obj_add_flag(b, LV_OBJ_FLAG_HIDDEN);
                s_br_left--;
                s_br_score++;
                br_update_score();
                s_br_dy = -s_br_dy;
                if (s_br_left <= 0)
                {
                    s_br_state = BR_WON;
                    char buf[64];
                    snprintf(buf, sizeof(buf), "胜利! 分数: %d  中键重来", s_br_score);
                    br_set_msg(buf);
                }
                break;
            }
        }
    }

    /* 掉出屏幕 */
    if (s_br_state == BR_RUNNING && s_br_ball_y + BR_BALL_SIZE >= SCR_H)
    {
        s_br_state = BR_LOST;
        s_br_ball_y = SCR_H - BR_BALL_SIZE;
        char buf[64];
        snprintf(buf, sizeof(buf), "失误! 分数: %d  中键重来", s_br_score);
        br_set_msg(buf);
    }

    lv_obj_set_pos(s_br_ball, s_br_ball_x, s_br_ball_y);
}

static void breakout_setup(void)
{
    for (int r = 0; r < BR_ROWS; r++)
    {
        for (int c = 0; c < BR_COLS; c++)
        {
            s_br_brick[r][c] = make_rect(s_stage_root,
                                         BR_BRICK_X0 + c * BR_BRICK_STEP_X,
                                         BR_BRICK_Y0 + r * BR_BRICK_STEP_Y,
                                         BR_BRICK_W, BR_BRICK_H);
        }
    }
    s_br_left = BR_ROWS * BR_COLS;
    s_br_score = 0;
    s_br_state = BR_READY;

    s_br_paddle_x = (SCR_W - BR_PADDLE_W) / 2;
    s_br_paddle = make_rect(s_stage_root, s_br_paddle_x, BR_PADDLE_Y, BR_PADDLE_W, BR_PADDLE_H);
    s_br_ball_x = s_br_paddle_x + BR_PADDLE_W / 2 - BR_BALL_SIZE / 2;
    s_br_ball_y = BR_PADDLE_Y - BR_BALL_SIZE;
    s_br_ball = make_rect(s_stage_root, s_br_ball_x, s_br_ball_y, BR_BALL_SIZE, BR_BALL_SIZE);
    s_br_dx = BR_BALL_SPEED;
    s_br_dy = -BR_BALL_SPEED;

    s_br_score_lbl = make_label(s_stage_root, 6, 2, 220, 18, &ui_font_siyuanheiti_16, COLOR_BLACK, "分数: 0");
    lv_obj_set_style_text_align(s_br_score_lbl, LV_TEXT_ALIGN_LEFT, 0);
    s_br_msg_lbl = make_label(s_stage_root, 0, 78, SCR_W, 26, &ui_font_siyuanheiti_20, COLOR_BLACK,
                              "左右键移动  中键发球  长按返回");

    s_timer = lv_timer_create(breakout_tick, 33, NULL);
}

static void breakout_left(void)
{
    if (s_br_state == BR_READY || s_br_state == BR_RUNNING || s_br_state == BR_PAUSED)
    {
        br_set_paddle_x(s_br_paddle_x - 20);
    }
}

static void breakout_right(void)
{
    if (s_br_state == BR_READY || s_br_state == BR_RUNNING || s_br_state == BR_PAUSED)
    {
        br_set_paddle_x(s_br_paddle_x + 20);
    }
}

static void breakout_center(void)
{
    if (s_br_state == BR_READY)
    {
        s_br_state = BR_RUNNING;
        s_br_dx = (esp_random() & 1U) ? BR_BALL_SPEED : -BR_BALL_SPEED;
        s_br_dy = -BR_BALL_SPEED;
        br_set_msg("");
    }
    else if (s_br_state == BR_RUNNING)
    {
        s_br_state = BR_PAUSED;
        br_set_msg("已暂停  中键继续");
    }
    else if (s_br_state == BR_PAUSED)
    {
        s_br_state = BR_RUNNING;
        br_set_msg("");
    }
    else
    {
        enter_game(VIEW_BREAKOUT);
    }
}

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
static lv_obj_t *s_fl_msg_lbl;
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
        lv_label_set_text(s_fl_msg_lbl, buf);
    }
}

static void flappy_setup(void)
{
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

    s_fl_score_lbl = make_label(s_stage_root, 0, 2, SCR_W, 18, &ui_font_siyuanheiti_16, COLOR_BLACK, "分数: 0");
    s_fl_msg_lbl = make_label(s_stage_root, 0, 70, SCR_W, 26, &ui_font_siyuanheiti_20, COLOR_BLACK, "中键开始");
    make_label(s_stage_root, 0, 150, SCR_W, 18, &ui_font_siyuanheiti_16, COLOR_BLACK,
               "中键跳跃  长按返回");

    s_timer = lv_timer_create(flappy_tick, FL_TICK_MS, NULL);
}

static void flappy_left(void)
{
}

static void flappy_right(void)
{
}

static void flappy_center(void)
{
    if (s_fl_state == FL_READY)
    {
        s_fl_state = FL_PLAYING;
        s_fl_vy = FL_FLAP_VY_FP;
        lv_label_set_text(s_fl_msg_lbl, "");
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

/* ========== 游戏 3：记忆翻牌 ========== */

#define MEM_COLS 4
#define MEM_ROWS 3
#define MEM_COUNT (MEM_COLS * MEM_ROWS)
#define MEM_CARD_W 80
#define MEM_CARD_H 42
#define MEM_X0 20
#define MEM_Y0 24
#define MEM_STEP_X 88
#define MEM_STEP_Y 48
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

static void memory_center(void)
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

static void memory_setup(void)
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

    s_mem_hud = make_label(s_stage_root, 6, 2, 372, 18, &ui_font_siyuanheiti_16, COLOR_BLACK, "步数: 0  配对: 0/6");
    lv_obj_set_style_text_align(s_mem_hud, LV_TEXT_ALIGN_LEFT, 0);

    s_mem_cur = 0;
    s_mem_first = -1;
    s_mem_second = -1;
    s_mem_wait = 0;
    s_mem_moves = 0;
    s_mem_pairs = 0;

    memory_refresh_cards();

    s_timer = lv_timer_create(memory_tick, 33, NULL);
}

static void memory_left(void)
{
    memory_move(-1);
}

static void memory_right(void)
{
    memory_move(1);
}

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
    lv_label_set_text(s_qz_status_lbl, "左右键选择  中键确认");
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

static void vocab_setup(void)
{
    s_qz_hud_lbl = make_label(s_stage_root, 0, 2, SCR_W, 18, &ui_font_siyuanheiti_16, COLOR_BLACK, "第 1 题  答对 0/0");
    s_qz_word_lbl = make_label(s_stage_root, 0, 20, SCR_W, 43, &ui_font_roboto_condensed_3_40, COLOR_BLACK, "...");

    const int xs[2] = {8, 196};
    const int ys[2] = {68, 102};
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
                                 "左右键选择  中键确认");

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

static void vocab_left(void)
{
    if (s_qz_answered)
    {
        return;
    }
    s_qz_sel = (s_qz_sel + QZ_OPT_COUNT - 1) % QZ_OPT_COUNT;
    vocab_refresh_tiles();
}

static void vocab_right(void)
{
    if (s_qz_answered)
    {
        return;
    }
    s_qz_sel = (s_qz_sel + 1) % QZ_OPT_COUNT;
    vocab_refresh_tiles();
}

static void vocab_center(void)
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
