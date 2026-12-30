#include "game_zone_priv.h"

#include <stdio.h>
#include <string.h>

#include "esp_random.h"
#include "fonts.h"
#include "lvgl.h"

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
static game_msg_t s_br_msg;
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
    game_msg_set(&s_br_msg, msg);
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

void breakout_setup(void)
{
    {
        lv_obj_t *title = make_label(s_stage_root, 6, 2, 80, 18, &ui_font_siyuanheiti_16, COLOR_BLACK, "打砖块");
        lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_LEFT, 0);
    }
    make_hline(s_stage_root, 20);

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

    s_br_score_lbl = make_label(s_stage_root, 200, 2, 178, 18, &ui_font_siyuanheiti_16, COLOR_BLACK, "分数: 0");
    lv_obj_set_style_text_align(s_br_score_lbl, LV_TEXT_ALIGN_RIGHT, 0);
    make_msg_card(s_stage_root, &s_br_msg, 78);
    br_set_msg("左右移动  中键发球  长按返回");

    s_timer = lv_timer_create(breakout_tick, 33, NULL);
}

void breakout_left(void)
{
    if (s_br_state == BR_READY || s_br_state == BR_RUNNING || s_br_state == BR_PAUSED)
    {
        br_set_paddle_x(s_br_paddle_x - 20);
    }
}

void breakout_right(void)
{
    if (s_br_state == BR_READY || s_br_state == BR_RUNNING || s_br_state == BR_PAUSED)
    {
        br_set_paddle_x(s_br_paddle_x + 20);
    }
}

void breakout_center(void)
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

