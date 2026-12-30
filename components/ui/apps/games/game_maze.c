#include "game_zone_priv.h"

#include <stdio.h>
#include <string.h>

#include "esp_random.h"
#include "fonts.h"
#include "lvgl.h"

/* ========== 游戏 5：第一人称迷宫 ========== */

#define MZ_MAP 16
#define MZ_ROOMS 7
#define MZ_MINI 2
#define MZ_MINI_X 348
#define MZ_MINI_Y 22
#define MZ_DEPTH 4

enum
{
    MZ_PLAYING = 0,
    MZ_WON,
};

/* 1=墙 0=路 2=出口。每次进入或重开时随机生成。 */
static uint8_t s_mz_map[MZ_MAP][MZ_MAP];

static lv_obj_t *s_mz_view;
static lv_obj_t *s_mz_status;
static game_msg_t s_mz_msg;
static int s_mz_cx;
static int s_mz_cy;
static int s_mz_face; /* 0东 1南 2西 3北 */
static int s_mz_steps;
static int s_mz_state;
static int s_mz_qx[MZ_MAP * MZ_MAP];
static int s_mz_qy[MZ_MAP * MZ_MAP];
static int s_mz_dist[MZ_MAP][MZ_MAP];

static const int s_mz_dx[4] = {1, 0, -1, 0};
static const int s_mz_dy[4] = {0, 1, 0, -1};

/* 由近到远的走廊框，形成第一人称透视 */
static const int s_mz_fx0[MZ_DEPTH + 1] = {4, 46, 86, 120, 148};
static const int s_mz_fx1[MZ_DEPTH + 1] = {336, 294, 254, 220, 192};
static const int s_mz_fy0[MZ_DEPTH + 1] = {24, 40, 54, 66, 76};
static const int s_mz_fy1[MZ_DEPTH + 1] = {142, 126, 112, 100, 90};

static uint8_t mz_cell(int x, int y)
{
    if (x < 0 || y < 0 || x >= MZ_MAP || y >= MZ_MAP)
    {
        return 1;
    }
    return s_mz_map[y][x];
}

static void mz_generate_map(void)
{
    static const int k_dx[4] = {1, -1, 0, 0};
    static const int k_dy[4] = {0, 0, 1, -1};
    uint8_t visited[MZ_ROOMS][MZ_ROOMS];
    uint8_t stack_x[MZ_ROOMS * MZ_ROOMS];
    uint8_t stack_y[MZ_ROOMS * MZ_ROOMS];
    int stack_n = 0;
    int x;
    int y;
    int best_x = 1;
    int best_y = 1;
    int best_dist = -1;
    int qh = 0;
    int qt = 0;

    for (y = 0; y < MZ_MAP; y++)
    {
        for (x = 0; x < MZ_MAP; x++)
        {
            s_mz_map[y][x] = 1;
            s_mz_dist[y][x] = -1;
        }
    }
    memset(visited, 0, sizeof(visited));

    s_mz_map[1][1] = 0;
    visited[0][0] = 1;
    stack_x[stack_n] = 0;
    stack_y[stack_n] = 0;
    stack_n++;

    while (stack_n > 0)
    {
        int rx = stack_x[stack_n - 1];
        int ry = stack_y[stack_n - 1];
        int cand[4];
        int cand_n = 0;
        int i;

        for (i = 0; i < 4; i++)
        {
            int nx = rx + k_dx[i];
            int ny = ry + k_dy[i];
            if (nx >= 0 && ny >= 0 && nx < MZ_ROOMS && ny < MZ_ROOMS && !visited[ny][nx])
            {
                cand[cand_n++] = i;
            }
        }

        if (cand_n == 0)
        {
            stack_n--;
            continue;
        }

        i = cand[esp_random() % (uint32_t)cand_n];
        {
            int nx = rx + k_dx[i];
            int ny = ry + k_dy[i];
            int cx = 1 + rx * 2;
            int cy = 1 + ry * 2;
            s_mz_map[cy + k_dy[i]][cx + k_dx[i]] = 0;
            s_mz_map[1 + ny * 2][1 + nx * 2] = 0;
            visited[ny][nx] = 1;
            stack_x[stack_n] = (uint8_t)nx;
            stack_y[stack_n] = (uint8_t)ny;
            stack_n++;
        }
    }

    s_mz_qx[qt] = 1;
    s_mz_qy[qt] = 1;
    qt++;
    s_mz_dist[1][1] = 0;
    while (qh < qt)
    {
        int cx = s_mz_qx[qh];
        int cy = s_mz_qy[qh];
        int i;
        qh++;
        if (s_mz_dist[cy][cx] > best_dist)
        {
            best_dist = s_mz_dist[cy][cx];
            best_x = cx;
            best_y = cy;
        }
        for (i = 0; i < 4; i++)
        {
            int nx = cx + k_dx[i];
            int ny = cy + k_dy[i];
            if (nx > 0 && ny > 0 && nx < MZ_MAP - 1 && ny < MZ_MAP - 1 &&
                s_mz_map[ny][nx] == 0 && s_mz_dist[ny][nx] < 0)
            {
                s_mz_dist[ny][nx] = s_mz_dist[cy][cx] + 1;
                s_mz_qx[qt] = nx;
                s_mz_qy[qt] = ny;
                qt++;
            }
        }
    }

    if (best_x == 1 && best_y == 1)
    {
        best_x = 1 + (MZ_ROOMS - 1) * 2;
        best_y = 1 + (MZ_ROOMS - 1) * 2;
        s_mz_map[best_y][best_x] = 0;
    }
    s_mz_map[best_y][best_x] = 2;
}

static void mz_face_open_dir(void)
{
    int i;
    for (i = 0; i < 4; i++)
    {
        if (mz_cell(1 + s_mz_dx[i], 1 + s_mz_dy[i]) != 1)
        {
            s_mz_face = i;
            return;
        }
    }
    s_mz_face = 0;
}

static void mz_reset(void)
{
    mz_generate_map();
    s_mz_cx = 1;
    s_mz_cy = 1;
    s_mz_steps = 0;
    s_mz_state = MZ_PLAYING;
    mz_face_open_dir();
}

static void mz_fill_rect(lv_layer_t *layer, int x1, int y1, int x2, int y2, uint32_t color)
{
    lv_draw_rect_dsc_t dsc;
    lv_area_t area;

    if (x2 < x1 || y2 < y1)
    {
        return;
    }
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color = lv_color_hex(color);
    dsc.bg_opa = LV_OPA_COVER;
    dsc.border_width = 0;
    dsc.radius = 0;
    area.x1 = x1;
    area.y1 = y1;
    area.x2 = x2;
    area.y2 = y2;
    lv_draw_rect(layer, &dsc, &area);
}

static void mz_draw_hline(lv_layer_t *layer, int x1, int x2, int y, uint32_t color)
{
    mz_fill_rect(layer, x1, y, x2, y, color);
}

static void mz_draw_vline(lv_layer_t *layer, int x, int y1, int y2, uint32_t color)
{
    mz_fill_rect(layer, x, y1, x, y2, color);
}

static void mz_draw_side_wall(lv_layer_t *layer, const lv_area_t *coords,
                              int depth, int left)
{
    int x_near = left ? s_mz_fx0[depth] : s_mz_fx1[depth];
    int x_far = left ? s_mz_fx0[depth + 1] : s_mz_fx1[depth + 1];
    int y;
    int y0 = s_mz_fy0[depth];
    int y1 = s_mz_fy1[depth];
    int y0f = s_mz_fy0[depth + 1];
    int y1f = s_mz_fy1[depth + 1];

    for (y = y0; y <= y1; y++)
    {
        int t_num = y - y0;
        int t_den = y1 - y0;
        int yy = y;
        int xf;
        int xa;
        int xb;
        if (t_den < 1)
        {
            t_den = 1;
        }
        if (yy < y0f)
        {
            yy = y0f;
        }
        if (yy > y1f)
        {
            yy = y1f;
        }
        xf = x_near + (x_far - x_near) * t_num / t_den;
        if (left)
        {
            xa = x_near;
            xb = xf;
        }
        else
        {
            xa = xf;
            xb = x_near;
        }
        mz_draw_hline(layer, coords->x1 + xa, coords->x1 + xb, coords->y1 + y, COLOR_BLACK);
    }

    /* 墙沿用白线勾出来，走廊边界更清楚 */
    mz_draw_vline(layer, coords->x1 + x_near, coords->y1 + y0, coords->y1 + y1, COLOR_WHITE);
    mz_draw_vline(layer, coords->x1 + x_far, coords->y1 + y0f, coords->y1 + y1f, COLOR_WHITE);
}

static void mz_draw_front(lv_layer_t *layer, const lv_area_t *coords, int depth, int exit_wall)
{
    int x0 = s_mz_fx0[depth];
    int x1 = s_mz_fx1[depth];
    int y0 = s_mz_fy0[depth];
    int y1 = s_mz_fy1[depth];

    mz_fill_rect(layer, coords->x1 + x0, coords->y1 + y0,
                 coords->x1 + x1, coords->y1 + y1, COLOR_BLACK);
    mz_draw_hline(layer, coords->x1 + x0, coords->x1 + x1, coords->y1 + y0, COLOR_WHITE);
    mz_draw_hline(layer, coords->x1 + x0, coords->x1 + x1, coords->y1 + y1, COLOR_WHITE);
    mz_draw_vline(layer, coords->x1 + x0, coords->y1 + y0, coords->y1 + y1, COLOR_WHITE);
    mz_draw_vline(layer, coords->x1 + x1, coords->y1 + y0, coords->y1 + y1, COLOR_WHITE);

    if (exit_wall)
    {
        int mx = (x0 + x1) / 2;
        mz_fill_rect(layer, coords->x1 + mx - 8, coords->y1 + y0 + 4,
                     coords->x1 + mx + 8, coords->y1 + y1 - 4, COLOR_WHITE);
        mz_draw_vline(layer, coords->x1 + mx, coords->y1 + y0 + 4,
                      coords->y1 + y1 - 4, COLOR_BLACK);
    }
}

static void mz_draw_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t coords;
    int depth;
    int vx = s_mz_cx;
    int vy = s_mz_cy;
    int left_face = (s_mz_face + 3) & 3;
    int right_face = (s_mz_face + 1) & 3;
    int mx;
    int my;

    lv_obj_get_coords(obj, &coords);

    mz_fill_rect(layer, coords.x1, coords.y1 + 21,
                 coords.x1 + 340, coords.y1 + 145, COLOR_WHITE);

    for (depth = 0; depth < MZ_DEPTH; depth++)
    {
        int fx = vx + s_mz_dx[s_mz_face];
        int fy = vy + s_mz_dy[s_mz_face];
        uint8_t front = mz_cell(fx, fy);
        uint8_t left = mz_cell(vx + s_mz_dx[left_face], vy + s_mz_dy[left_face]);
        uint8_t right = mz_cell(vx + s_mz_dx[right_face], vy + s_mz_dy[right_face]);

        if (left == 1)
        {
            mz_draw_side_wall(layer, &coords, depth, 1);
        }
        if (right == 1)
        {
            mz_draw_side_wall(layer, &coords, depth, 0);
        }

        if (front == 1 || front == 2)
        {
            mz_draw_front(layer, &coords, depth + 1, front == 2);
            break;
        }

        vx = fx;
        vy = fy;
    }

    mz_fill_rect(layer, coords.x1 + MZ_MINI_X - 1, coords.y1 + MZ_MINI_Y - 1,
                 coords.x1 + MZ_MINI_X + MZ_MAP * MZ_MINI,
                 coords.y1 + MZ_MINI_Y + MZ_MAP * MZ_MINI, COLOR_WHITE);
    mz_fill_rect(layer, coords.x1 + MZ_MINI_X - 1, coords.y1 + MZ_MINI_Y - 1,
                 coords.x1 + MZ_MINI_X + MZ_MAP * MZ_MINI,
                 coords.y1 + MZ_MINI_Y - 1, COLOR_BLACK);
    mz_fill_rect(layer, coords.x1 + MZ_MINI_X - 1, coords.y1 + MZ_MINI_Y + MZ_MAP * MZ_MINI,
                 coords.x1 + MZ_MINI_X + MZ_MAP * MZ_MINI,
                 coords.y1 + MZ_MINI_Y + MZ_MAP * MZ_MINI, COLOR_BLACK);
    mz_fill_rect(layer, coords.x1 + MZ_MINI_X - 1, coords.y1 + MZ_MINI_Y - 1,
                 coords.x1 + MZ_MINI_X - 1,
                 coords.y1 + MZ_MINI_Y + MZ_MAP * MZ_MINI, COLOR_BLACK);
    mz_fill_rect(layer, coords.x1 + MZ_MINI_X + MZ_MAP * MZ_MINI, coords.y1 + MZ_MINI_Y - 1,
                 coords.x1 + MZ_MINI_X + MZ_MAP * MZ_MINI,
                 coords.y1 + MZ_MINI_Y + MZ_MAP * MZ_MINI, COLOR_BLACK);

    for (my = 0; my < MZ_MAP; my++)
    {
        for (mx = 0; mx < MZ_MAP; mx++)
        {
            uint8_t cell = s_mz_map[my][mx];
            int x0 = coords.x1 + MZ_MINI_X + mx * MZ_MINI;
            int y0 = coords.y1 + MZ_MINI_Y + my * MZ_MINI;
            if (cell == 1)
            {
                mz_fill_rect(layer, x0, y0, x0 + MZ_MINI - 1, y0 + MZ_MINI - 1, COLOR_BLACK);
            }
            else if (cell == 2)
            {
                mz_fill_rect(layer, x0, y0, x0, y0, COLOR_BLACK);
                mz_fill_rect(layer, x0 + 1, y0 + 1, x0 + 1, y0 + 1, COLOR_BLACK);
            }
            if (mx == s_mz_cx && my == s_mz_cy)
            {
                mz_fill_rect(layer, x0, y0, x0 + MZ_MINI - 1, y0 + MZ_MINI - 1, COLOR_BLACK);
            }
        }
    }

    mz_fill_rect(layer, coords.x1, coords.y1, coords.x1 + SCR_W - 1, coords.y1 + 19, COLOR_WHITE);
    mz_fill_rect(layer, coords.x1, coords.y1 + 20, coords.x1 + SCR_W - 1, coords.y1 + 20, COLOR_BLACK);
    mz_fill_rect(layer, coords.x1, coords.y1 + 146, coords.x1 + SCR_W - 1, coords.y1 + SCR_H - 1, COLOR_WHITE);
    mz_fill_rect(layer, coords.x1, coords.y1 + 146, coords.x1 + SCR_W - 1, coords.y1 + 146, COLOR_BLACK);
}

static void mz_render(void)
{
    if (s_mz_view != NULL)
    {
        lv_obj_invalidate(s_mz_view);
    }
}

static void mz_update_status(void)
{
    char buf[48];
    if (s_mz_status == NULL)
    {
        return;
    }
    snprintf(buf, sizeof(buf), "步数 %d  左右转向  中键前进", s_mz_steps);
    lv_label_set_text(s_mz_status, buf);
}

static void mz_try_move(void)
{
    int nx;
    int ny;
    uint8_t cell;

    if (s_mz_state != MZ_PLAYING)
    {
        return;
    }

    nx = s_mz_cx + s_mz_dx[s_mz_face];
    ny = s_mz_cy + s_mz_dy[s_mz_face];
    cell = mz_cell(nx, ny);
    if (cell == 1)
    {
        mz_update_status();
        mz_render();
        return;
    }

    s_mz_cx = nx;
    s_mz_cy = ny;
    s_mz_steps++;

    if (cell == 2)
    {
        char buf[48];
        s_mz_state = MZ_WON;
        snprintf(buf, sizeof(buf), "找到出口! 步数 %d  中键再来", s_mz_steps);
        game_msg_set(&s_mz_msg, buf);
    }
    mz_update_status();
    mz_render();
}

void maze_setup(void)
{
    s_mz_view = lv_obj_create(s_stage_root);
    lv_obj_remove_style_all(s_mz_view);
    lv_obj_set_pos(s_mz_view, 0, 0);
    lv_obj_set_size(s_mz_view, SCR_W, SCR_H);
    lv_obj_remove_flag(s_mz_view, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(s_mz_view, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(s_mz_view, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_mz_view, 0, 0);
    lv_obj_set_style_pad_all(s_mz_view, 0, 0);
    lv_obj_add_event_cb(s_mz_view, mz_draw_cb, LV_EVENT_DRAW_MAIN, NULL);

    {
        lv_obj_t *title = make_label(s_stage_root, 6, 2, 80, 18, &ui_font_siyuanheiti_16, COLOR_BLACK, "迷宫");
        lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_LEFT, 0);
        lv_obj_set_style_bg_opa(title, LV_OPA_TRANSP, 0);
    }
    {
        lv_obj_t *hint = make_label(s_stage_root, 250, 2, 92, 18, &ui_font_siyuanheiti_16, COLOR_BLACK, "长按返回");
        lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_set_style_bg_opa(hint, LV_OPA_TRANSP, 0);
    }

    s_mz_status = make_label(s_stage_root, 4, 148, 250, 18, &ui_font_siyuanheiti_16, COLOR_BLACK, "");
    lv_obj_set_style_text_align(s_mz_status, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_bg_opa(s_mz_status, LV_OPA_TRANSP, 0);

    make_msg_card(s_stage_root, &s_mz_msg, 66);
    game_msg_set(&s_mz_msg, "");

    mz_reset();
    mz_update_status();
    mz_render();
}

void maze_left(void)
{
    s_mz_face = (s_mz_face + 3) & 3;
    mz_render();
}

void maze_right(void)
{
    s_mz_face = (s_mz_face + 1) & 3;
    mz_render();
}

void maze_center(void)
{
    if (s_mz_state == MZ_WON)
    {
        game_msg_set(&s_mz_msg, "");
        mz_reset();
        mz_update_status();
        mz_render();
        return;
    }
    mz_try_move();
}
