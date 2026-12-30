#include "game_zone_priv.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "esp_random.h"
#include "fonts.h"
#include "lvgl.h"
#include "draw/lv_image_decoder_private.h"

/* ========== 游戏 5：第一人称迷宫（实时光线投射渲染） ========== */

#define MZ_MAP 16
#define MZ_ROOMS 7
#define MZ_MINI 4
#define MZ_MINI_X 316
#define MZ_MINI_Y 24

/* 帧缓冲：全屏 1bpp 位图，MSB 在左，1=白 0=黑，与 LVGL I1 布局一致 */
#define MZ_STRIDE (SCR_W / 8)
#define MZ_VIEW_Y0 21
#define MZ_VIEW_Y1 145
#define MZ_VIEW_MID ((MZ_VIEW_Y0 + MZ_VIEW_Y1) / 2) /* 83，视平线 */
#define MZ_HORIZON_ROW (MZ_VIEW_MID - MZ_VIEW_Y0)   /* 62 */
#define MZ_FLOOR_ROWS (MZ_VIEW_Y1 - MZ_VIEW_MID)    /* 62 */

#define MZ_TAN_HALF_FOV 0.7f  /* 水平视场角约 70 度 */
#define MZ_WALL_SCALE 274.0f  /* 距离 1 格的墙面在屏幕上的像素高度 */
#define MZ_TURN_SPEED 200.0f  /* 转向角速度，度/秒（30 度约 150ms） */
#define MZ_MOVE_MS 190        /* 单步前进动画时长 */
#define MZ_BUMP_MS 170        /* 撞墙动画时长 */
#define MZ_BUMP_DEPTH 0.10f   /* 撞墙时向前探出距离，单位格 */
#define MZ_FOG_DIV 0.42f      /* 距离雾衰减系数 */
#define MZ_TEX 32             /* 程序化纹理边长（texel） */
#define MZ_MAX_DDA 40
#define MZ_RAYS (SCR_W / 2)   /* 每 2px 一条射线 */

enum
{
    MZ_PLAYING = 0,
    MZ_WON,
};

enum
{
    MZ_IDLE = 0,
    MZ_TURN,
    MZ_MOVE,
    MZ_BUMP,
};

/* 1=墙 0=路 2=出口。每次进入或重开时随机生成。 */
static uint8_t s_mz_map[MZ_MAP][MZ_MAP];

static lv_obj_t *s_mz_view;
static lv_obj_t *s_mz_status;
static game_msg_t s_mz_msg;
static float s_mz_px;            /* 玩家坐标（格），格中心为 n+0.5 */
static float s_mz_py;
static float s_mz_angle;         /* 当前视角，度，0=东(+x) 90=南(+y) */
static float s_mz_target;        /* 转向动画目标角 */
static int s_mz_steps;
static int s_mz_state;
static int s_mz_anim;
static uint32_t s_mz_last_ms;
static uint32_t s_mz_anim_t0;
static int s_mz_move_ms;
static float s_mv_from_x;
static float s_mv_from_y;
static float s_mv_to_x;
static float s_mv_to_y;
static bool s_mz_move_pending;   /* 转向中按了前进，转向结束后走 */
static int s_mz_turn_pending;    /* 移动中按了转向，移动结束后转 */
static bool s_mz_blink;          /* 小地图出口标记闪烁相位 */
static uint32_t s_mz_blink_ms;

static int s_mz_qx[MZ_MAP * MZ_MAP];
static int s_mz_qy[MZ_MAP * MZ_MAP];
static int s_mz_dist[MZ_MAP][MZ_MAP];

static const int s_mz_dx[4] = {1, 0, -1, 0};
static const int s_mz_dy[4] = {0, 1, 0, -1};

/* 4x4 Bayer 有序抖动阈值表（0..255） */
static const uint8_t s_mz_bayer_t[16] = {
    8, 136, 40, 168,
    200, 72, 232, 104,
    56, 184, 24, 152,
    248, 120, 216, 88,
};

/* 静态 1bpp 全屏帧缓冲，交给 LVGL 按 I1 图像零拷贝绘制 */
LV_DRAW_BUF_DEFINE_STATIC(s_mz_decbuf, SCR_W, SCR_H, LV_COLOR_FORMAT_I1);

/* 供解码器识别的图像描述符（setup 时指向帧缓冲数据） */
static lv_image_dsc_t s_mz_img_dsc = {
    .header = {
        .magic = LV_IMAGE_HEADER_MAGIC,
        .cf = LV_COLOR_FORMAT_I1,
        .flags = 0,
        .w = SCR_W,
        .h = SCR_H,
        .stride = MZ_STRIDE,
        .reserved_2 = 0,
    },
    .data = NULL, /* setup 里指向帧缓冲 */
    .data_size = MZ_STRIDE * SCR_H,
};

static lv_image_decoder_t *s_mz_decoder = NULL;
static bool s_mz_buf_inited = false;
static bool s_mz_bg_ready = false;

/* 背景（标题栏/状态栏白底 + 3D 区天地渐变），只算一次，每帧 memcpy */
static uint8_t s_mz_bg[SCR_H][MZ_STRIDE];

/* 每条射线的命中信息，用于描边（垂直几何边 + 水平轮廓边） */
static float s_ray_perp[MZ_RAYS];
static float s_ray_plane[MZ_RAYS];
static uint8_t s_ray_cell[MZ_RAYS];
static uint8_t s_ray_side[MZ_RAYS];
static int s_ray_sy[MZ_RAYS];
static int s_ray_ey[MZ_RAYS];

#define MZ_FB ((uint8_t (*)[MZ_STRIDE])s_mz_decbuf.data)

/* 帧缓冲位极性：置 1 = 白色，清 0 = 黑色（与 LVGL I1 一致） */
static inline void mz_fb_px(int x, int y, bool black)
{
    uint8_t *p;
    uint8_t m;

    if (x < 0 || y < 0 || x >= SCR_W || y >= SCR_H)
    {
        return;
    }
    p = &MZ_FB[y][x >> 3];
    m = (uint8_t)(0x80u >> (x & 7));
    if (black)
    {
        *p &= (uint8_t)~m;
    }
    else
    {
        *p |= m;
    }
}

/* 异或画点：黑底上出白点、白底上出黑点，用于跨背景的方向箭头 */
static inline void mz_fb_px_xor(int x, int y)
{
    if (x < 0 || y < 0 || x >= SCR_W || y >= SCR_H)
    {
        return;
    }
    MZ_FB[y][x >> 3] ^= (uint8_t)(0x80u >> (x & 7));
}

static void mz_fb_fill(int x1, int y1, int x2, int y2, bool black)
{
    int x;
    int y;

    for (y = y1; y <= y2; y++)
    {
        for (x = x1; x <= x2; x++)
        {
            mz_fb_px(x, y, black);
        }
    }
}

static uint8_t mz_cell(int x, int y)
{
    if (x < 0 || y < 0 || x >= MZ_MAP || y >= MZ_MAP)
    {
        return 1;
    }
    return s_mz_map[y][x];
}

/* ---------- 迷宫生成：递归回溯 + BFS 最远点放出口 ---------- */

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

static int mz_face_open_dir(void)
{
    int i;
    for (i = 0; i < 4; i++)
    {
        if (mz_cell(1 + s_mz_dx[i], 1 + s_mz_dy[i]) != 1)
        {
            return i;
        }
    }
    return 0;
}

/* ---------- 角度辅助 ---------- */

static float mz_snap_cardinal(float a)
{
    return roundf(a / 90.0f) * 90.0f;
}

static int mz_cardinal(float a)
{
    int idx = (int)lroundf(a / 90.0f) % 4;
    return (idx + 4) % 4;
}

/* ---------- 程序化墙面材质 ---------- */

/* 砖墙：灰缝 + 每块砖随机明暗 + 底部压边，立体感 */
static inline int mz_brick_texel(int u, int v)
{
    int row = v >> 3;          /* 32 高按 8 texel 一排，共 4 排 */
    int shift = (row & 1) ? 8 : 0;
    int uu = u + shift;
    uint32_t h;
    int b;

    if ((v & 7) == 0 || (uu & 15) == 0)
    {
        return 45;             /* 灰缝 */
    }
    h = (uint32_t)row * 0x9E3779B1u ^ (uint32_t)(uu >> 4) * 0x85EBCA77u;
    h ^= h >> 13;
    h *= 0xC2B2AE35u;
    h ^= h >> 16;
    b = 175 + (int)(h & 63);   /* 175..238，砖与砖有差异 */
    if ((v & 7) == 7)
    {
        b -= 30;               /* 砖底压边 */
    }
    if ((uu & 15) == 15)
    {
        b -= 20;               /* 砖侧压边 */
    }
    return b;
}

/* 出口门：深色门框 + 白门体 + 顶部横梁 + 竖栏杆（栅栏门），辨识度最高 */
static inline int mz_exit_texel(int u, int v)
{
    if (u < 2 || u > 29 || v < 2 || v > 29)
    {
        return 28;             /* 门框 */
    }
    if (v >= 5 && v <= 9)
    {
        return 245;            /* 顶部横梁 */
    }
    if ((u >= 7 && u <= 8) || (u >= 15 && u <= 16) || (u >= 23 && u <= 24))
    {
        return 25;             /* 竖栏杆 */
    }
    return 235;
}

static inline int mz_texel(uint8_t cell, int u, int v)
{
    if (cell == 2)
    {
        return mz_exit_texel(u, v);
    }
    return mz_brick_texel(u, v);
}

/* ---------- 背景（一次构建） ---------- */

static void mz_build_bg(void)
{
    int x;
    int y;

    for (y = 0; y < SCR_H; y++)
    {
        for (x = 0; x < SCR_W; x++)
        {
            bool white;

            if (y < MZ_VIEW_Y0)
            {
                white = (y != 20); /* 标题栏白底，y20 黑色分隔线 */
            }
            else if (y > MZ_VIEW_Y1)
            {
                white = (y != 146); /* 状态栏白底，y146 黑色分隔线 */
            }
            else
            {
                /* 天地渐变：视平线最暗（远处），上下靠近视者变亮 */
                int d = y - MZ_VIEW_MID;
                int shade;

                if (d < 0)
                {
                    shade = 16 + (-d) * 74 / MZ_HORIZON_ROW;
                }
                else
                {
                    shade = 16 + d * 150 / MZ_FLOOR_ROWS;
                }
                shade += (((x >> 1) ^ (y << 1)) & 3) * 7 - 10; /* 轻噪点 */
                if (shade < 0)
                {
                    shade = 0;
                }
                if (shade > 255)
                {
                    shade = 255;
                }
                white = shade > s_mz_bayer_t[((y & 3) << 2) + (x & 3)];
            }
            if (white)
            {
                s_mz_bg[y][x >> 3] |= (uint8_t)(0x80u >> (x & 7));
            }
            else
            {
                s_mz_bg[y][x >> 3] &= (uint8_t)~(0x80u >> (x & 7));
            }
        }
    }
}

/* ---------- 光线投射渲染 ---------- */

static void mz_draw_walls(void)
{
    static int col_tex[MZ_TEX];
    float rad = s_mz_angle * 3.14159265f / 180.0f;
    float dir_x = cosf(rad);
    float dir_y = sinf(rad);
    float plane_x = -dir_y * MZ_TAN_HALF_FOV;
    float plane_y = dir_x * MZ_TAN_HALF_FOV;
    int i;

    for (i = 0; i < SCR_W; i += 2)
    {
        float cam_x = 2.0f * i / SCR_W - 1.0f;
        float rdx = dir_x + plane_x * cam_x;
        float rdy = dir_y + plane_y * cam_x;
        int map_x = (int)s_mz_px;
        int map_y = (int)s_mz_py;
        float delta_x = (rdx != 0.0f) ? fabsf(1.0f / rdx) : 1e30f;
        float delta_y = (rdy != 0.0f) ? fabsf(1.0f / rdy) : 1e30f;
        int step_x = (rdx < 0.0f) ? -1 : 1;
        int step_y = (rdy < 0.0f) ? -1 : 1;
        float side_x = (rdx < 0.0f) ? (s_mz_px - map_x) * delta_x
                                    : (map_x + 1.0f - s_mz_px) * delta_x;
        float side_y = (rdy < 0.0f) ? (s_mz_py - map_y) * delta_y
                                    : (map_y + 1.0f - s_mz_py) * delta_y;
        uint8_t cell = 0;
        int side = 0;
        int n;

        for (n = 0; n < MZ_MAX_DDA; n++)
        {
            if (side_x < side_y)
            {
                side_x += delta_x;
                map_x += step_x;
                side = 0;
            }
            else
            {
                side_y += delta_y;
                map_y += step_y;
                side = 1;
            }
            cell = mz_cell(map_x, map_y);
            if (cell != 0)
            {
                break;
            }
        }

        {
            float perp = (side == 0) ? (side_x - delta_x) : (side_y - delta_y);
            float wall_x;
            float fz;
            int shade_q;
            int line_h;
            int y0;
            int sy;
            int ey;
            int u;
            int v;
            int tex_step;
            int tex_pos;
            int y;

            if (perp < 0.02f)
            {
                perp = 0.02f;
            }

            wall_x = (side == 0) ? (s_mz_py + perp * rdy) : (s_mz_px + perp * rdx);
            wall_x -= floorf(wall_x);
            u = (int)(wall_x * MZ_TEX) & (MZ_TEX - 1);

            /* 距离雾；出口门减半衰减，远处也能一眼认出 */
            fz = 1.8f / (1.0f + perp * MZ_FOG_DIV);
            if (cell == 2)
            {
                fz = fz * 0.5f + 0.5f;
            }
            if (fz > 1.0f)
            {
                fz = 1.0f;
            }
            if (fz < 0.10f)
            {
                fz = 0.10f;
            }
            shade_q = ((int)(fz * 255.0f) * ((side == 1) ? 165 : 256)) >> 8;

            for (v = 0; v < MZ_TEX; v++)
            {
                col_tex[v] = (mz_texel(cell, u, v) * shade_q) >> 8;
            }

            line_h = (int)(MZ_WALL_SCALE / perp);
            if (line_h < 2)
            {
                line_h = 2;
            }
            y0 = MZ_VIEW_MID - line_h / 2;
            sy = (y0 < MZ_VIEW_Y0) ? MZ_VIEW_Y0 : y0;
            ey = y0 + line_h;
            if (ey > MZ_VIEW_Y1 + 1)
            {
                ey = MZ_VIEW_Y1 + 1;
            }

            /* 记录命中面（平面坐标 + 类型），供描边判断几何边缘 */
            {
                int j = i >> 1;
                s_ray_perp[j] = perp;
                s_ray_cell[j] = cell;
                s_ray_side[j] = (uint8_t)side;
                s_ray_sy[j] = sy;
                s_ray_ey[j] = ey;
                s_ray_plane[j] = (side == 0) ? ((rdx > 0.0f) ? (float)map_x : (float)map_x + 1.0f)
                                             : ((rdy > 0.0f) ? (float)map_y : (float)map_y + 1.0f);
            }

            tex_step = (MZ_TEX << 16) / line_h;
            tex_pos = (sy - y0) * tex_step;
            for (y = sy; y < ey; y++)
            {
                int b = col_tex[(tex_pos >> 16) & (MZ_TEX - 1)];
                uint8_t *p = &MZ_FB[y][i >> 3];
                uint8_t mask = (uint8_t)(0xC0u >> (i & 7));
                uint8_t bits = 0;

                tex_pos += tex_step;
                if (b > s_mz_bayer_t[((y & 3) << 2) + (i & 3)])
                {
                    bits |= 0x80;
                }
                if (b > s_mz_bayer_t[((y & 3) << 2) + ((i + 1) & 3)])
                {
                    bits |= 0x40;
                }
                *p = (uint8_t)((*p & (uint8_t)~mask) | (uint8_t)(bits >> (i & 7)));
            }
        }
    }
}

/* ---------- 墙体描边：提高单色屏上的几何辨识度 ---------- */

static void mz_draw_edges(void)
{
    int j;
    int y;

    /* 垂直几何边缘：相邻射线命中不同墙面（拐角 / 深度突变 / 墙与门交界）。
     * 同一面连续递进的墙（同侧同平面同类型）不描，避免把平面切碎。 */
    for (j = 0; j + 1 < MZ_RAYS; j++)
    {
        bool edge = (s_ray_side[j] != s_ray_side[j + 1]) ||
                    (s_ray_cell[j] != s_ray_cell[j + 1]) ||
                    (fabsf(s_ray_plane[j] - s_ray_plane[j + 1]) > 0.01f);

        if (!edge)
        {
            continue;
        }

        /* 描在近处那面墙的可见范围内（远墙被近墙轮廓遮挡的部分不描） */
        {
            int x = (j + 1) * 2;
            int sy;
            int ey;

            if (s_ray_perp[j] <= s_ray_perp[j + 1])
            {
                sy = s_ray_sy[j];
                ey = s_ray_ey[j];
            }
            else
            {
                sy = s_ray_sy[j + 1];
                ey = s_ray_ey[j + 1];
            }
            for (y = sy; y < ey; y++)
            {
                mz_fb_px(x, y, true);
                mz_fb_px(x + 1, y, true);
            }
        }
    }

    /* 水平轮廓边缘：墙顶/墙底与天地的交界（墙贴到视区边界时该侧不描） */
    for (j = 0; j < MZ_RAYS; j++)
    {
        int x = j * 2;
        int sy = s_ray_sy[j];
        int ey = s_ray_ey[j];

        if (sy > MZ_VIEW_Y0)
        {
            mz_fb_fill(x, sy, x + 1, sy, true);
        }
        if (ey - 1 < MZ_VIEW_Y1)
        {
            mz_fb_fill(x, ey - 1, x + 1, ey - 1, true);
        }
    }
}

/* ---------- 小地图（右上角叠加） ---------- */

static void mz_draw_minimap(void)
{
    int mx;
    int my;
    int x0 = MZ_MINI_X - 2;
    int y0 = MZ_MINI_Y - 2;
    int x1 = MZ_MINI_X + MZ_MAP * MZ_MINI + 1;
    int y1 = MZ_MINI_Y + MZ_MAP * MZ_MINI + 1;

    /* 白底 + 黑边框，保证任意 3D 背景上都可读 */
    mz_fb_fill(x0, y0, x1, y1, false);
    for (mx = x0; mx <= x1; mx++)
    {
        mz_fb_px(mx, y0, true);
        mz_fb_px(mx, y1, true);
    }
    for (my = y0; my <= y1; my++)
    {
        mz_fb_px(x0, my, true);
        mz_fb_px(x1, my, true);
    }

    for (my = 0; my < MZ_MAP; my++)
    {
        for (mx = 0; mx < MZ_MAP; mx++)
        {
            uint8_t cell = s_mz_map[my][mx];
            int px0 = MZ_MINI_X + mx * MZ_MINI;
            int py0 = MZ_MINI_Y + my * MZ_MINI;

            if (cell == 1)
            {
                mz_fb_fill(px0, py0, px0 + MZ_MINI - 1, py0 + MZ_MINI - 1, true);
            }
            else if (cell == 2)
            {
                /* 出口：闪烁脉冲标记——空心大方框与实心块交替，静止时也闪 */
                if (s_mz_blink)
                {
                    int d;
                    for (d = -1; d <= MZ_MINI; d++)
                    {
                        mz_fb_px(px0 + d, py0 - 1, true);
                        mz_fb_px(px0 + d, py0 + MZ_MINI, true);
                    }
                    for (d = 0; d < MZ_MINI; d++)
                    {
                        mz_fb_px(px0 - 1, py0 + d, true);
                        mz_fb_px(px0 + MZ_MINI, py0 + d, true);
                    }
                }
                else
                {
                    mz_fb_fill(px0, py0, px0 + MZ_MINI - 1, py0 + MZ_MINI - 1, true);
                }
            }
        }
    }

    /* 玩家：实心块 + XOR 箭头指示朝向（黑底白箭头/白底黑箭头，随转向实时旋转） */
    {
        int cx = (int)s_mz_px;
        int cy = (int)s_mz_py;
        int px0 = MZ_MINI_X + cx * MZ_MINI;
        int py0 = MZ_MINI_Y + cy * MZ_MINI;
        float rad = s_mz_angle * 3.14159265f / 180.0f;
        float dir_x = cosf(rad);
        float dir_y = sinf(rad);
        float perp_x = -dir_y;
        float perp_y = dir_x;
        int ax = px0 + MZ_MINI / 2;
        int ay = py0 + MZ_MINI / 2;
        int lim_x0 = x0 + 1;
        int lim_y0 = y0 + 1;
        int lim_x1 = x1 - 1;
        int lim_y1 = y1 - 1;
        int tip_x = ax + (int)lroundf(dir_x * 7);
        int tip_y = ay + (int)lroundf(dir_y * 7);
        int k;

        /* 玩家标记：小圆形 ⊙——5×5 白底 + 黑圆环 + 中心黑点 */
        mz_fb_fill(px0, py0, px0 + 4, py0 + 4, false);
        {
            int c = px0 + 2;
            int r = py0 + 2;
            int d;

            for (d = -1; d <= 1; d++)
            {
                mz_fb_px(c + d, r - 2, true);
                mz_fb_px(c + d, r + 2, true);
                mz_fb_px(c - 2, r + d, true);
                mz_fb_px(c + 2, r + d, true);
            }
            mz_fb_px(c, r, true);
        }
        for (k = 3; k <= 7; k++)
        {
            int tx = ax + (int)lroundf(dir_x * k);
            int ty = ay + (int)lroundf(dir_y * k);

            if (tx >= lim_x0 && tx <= lim_x1 && ty >= lim_y0 && ty <= lim_y1)
            {
                mz_fb_px_xor(tx, ty);
            }
        }
        /* 箭头两翼 */
        if (tip_x + (int)lroundf(perp_x) >= lim_x0 &&
            tip_x + (int)lroundf(perp_x) <= lim_x1 &&
            tip_y + (int)lroundf(perp_y) >= lim_y0 &&
            tip_y + (int)lroundf(perp_y) <= lim_y1)
        {
            mz_fb_px_xor(tip_x + (int)lroundf(perp_x), tip_y + (int)lroundf(perp_y));
        }
        if (tip_x - (int)lroundf(perp_x) >= lim_x0 &&
            tip_x - (int)lroundf(perp_x) <= lim_x1 &&
            tip_y - (int)lroundf(perp_y) >= lim_y0 &&
            tip_y - (int)lroundf(perp_y) <= lim_y1)
        {
            mz_fb_px_xor(tip_x - (int)lroundf(perp_x), tip_y - (int)lroundf(perp_y));
        }
    }
}

static void mz_render_fb(void)
{
    memcpy(s_mz_decbuf.data, s_mz_bg, MZ_STRIDE * SCR_H);
    mz_draw_walls();
    mz_draw_edges();
    mz_draw_minimap();
}

static void mz_render(void)
{
    mz_render_fb();
    if (s_mz_view != NULL)
    {
        lv_obj_invalidate(s_mz_view);
    }
}

/* ---------- 自定义 I1 图像解码器：帧缓冲零拷贝直供 LVGL ---------- */

static lv_result_t mz_dec_info(lv_image_decoder_t *decoder, lv_image_decoder_dsc_t *dsc,
                               lv_image_header_t *header)
{
    (void)decoder;
    if (dsc->src != (const void *)&s_mz_img_dsc)
    {
        return LV_RESULT_INVALID;
    }
    *header = s_mz_img_dsc.header;
    return LV_RESULT_OK;
}

static lv_result_t mz_dec_open(lv_image_decoder_t *decoder, lv_image_decoder_dsc_t *dsc)
{
    (void)decoder;
    if (dsc->src != (const void *)&s_mz_img_dsc)
    {
        return LV_RESULT_INVALID;
    }
    dsc->header = s_mz_img_dsc.header;
    dsc->decoded = &s_mz_decbuf;
    return LV_RESULT_OK;
}

static void mz_register_decoder(void)
{
    if (s_mz_decoder != NULL)
    {
        return;
    }
    s_mz_decoder = lv_image_decoder_create();
    lv_image_decoder_set_info_cb(s_mz_decoder, mz_dec_info);
    lv_image_decoder_set_open_cb(s_mz_decoder, mz_dec_open);
}

/* ---------- 动画状态机 ---------- */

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

static void mz_try_move(void);

static void mz_finish_turn(void)
{
    s_mz_anim = MZ_IDLE;
    if (s_mz_angle >= 360.0f || s_mz_angle < 0.0f)
    {
        float k = floorf(s_mz_angle / 360.0f) * 360.0f;
        s_mz_angle -= k;
        s_mz_target -= k;
    }
    if (s_mz_move_pending)
    {
        s_mz_move_pending = false;
        mz_try_move();
    }
}

static void mz_finish_move(void)
{
    bool was_bump = (s_mz_anim == MZ_BUMP);

    /* 撞墙动画是探出后弹回，结束必须回到起点；只有正常移动才落在目标点 */
    s_mz_px = was_bump ? s_mv_from_x : s_mv_to_x;
    s_mz_py = was_bump ? s_mv_from_y : s_mv_to_y;
    s_mz_anim = MZ_IDLE;

    if (!was_bump)
    {
        s_mz_steps++;
        if (mz_cell((int)s_mz_px, (int)s_mz_py) == 2)
        {
            char buf[48];
            s_mz_state = MZ_WON;
            snprintf(buf, sizeof(buf), "找到出口! 步数 %d  中键再来", s_mz_steps);
            game_msg_set(&s_mz_msg, buf);
            mz_update_status();
            mz_render();
            return;
        }
        mz_update_status();
    }

    if (s_mz_turn_pending != 0)
    {
        s_mz_target += (float)s_mz_turn_pending;
        s_mz_turn_pending = 0;
        s_mz_anim = MZ_TURN;
    }
}

static void mz_try_move(void)
{
    int d;
    int cx;
    int cy;
    int nx;
    int ny;

    if (s_mz_state != MZ_PLAYING)
    {
        return;
    }

    /* 朝向不是正方向时，先自动转到位再走 */
    {
        float c = mz_snap_cardinal(s_mz_angle);
        if (fabsf(s_mz_angle - c) > 0.5f)
        {
            s_mz_target = c;
            s_mz_move_pending = true;
            s_mz_anim = MZ_TURN;
            return;
        }
        s_mz_angle = c;
        s_mz_target = c;
    }

    d = mz_cardinal(s_mz_angle);
    cx = (int)s_mz_px;
    cy = (int)s_mz_py;
    nx = cx + s_mz_dx[d];
    ny = cy + s_mz_dy[d];

    s_mv_from_x = s_mz_px;
    s_mv_from_y = s_mz_py;
    s_mz_anim_t0 = lv_tick_get();

    if (mz_cell(nx, ny) == 1)
    {
        s_mz_anim = MZ_BUMP;
        s_mz_move_ms = MZ_BUMP_MS;
        s_mv_to_x = s_mz_px + s_mz_dx[d] * MZ_BUMP_DEPTH;
        s_mv_to_y = s_mz_py + s_mz_dy[d] * MZ_BUMP_DEPTH;
    }
    else
    {
        s_mz_anim = MZ_MOVE;
        s_mz_move_ms = MZ_MOVE_MS;
        s_mv_to_x = nx + 0.5f;
        s_mv_to_y = ny + 0.5f;
    }
}

static void mz_anim_step(uint32_t dt)
{
    uint32_t now = lv_tick_get();
    bool changed = false;

    if (s_mz_state != MZ_PLAYING || s_mz_anim == MZ_IDLE)
    {
        return;
    }

    if (s_mz_anim == MZ_TURN)
    {
        float diff = s_mz_target - s_mz_angle;
        float step = MZ_TURN_SPEED * dt / 1000.0f;
        float ease;

        if (fabsf(diff) <= step)
        {
            s_mz_angle = s_mz_target;
            changed = true;
            mz_finish_turn();
        }
        else
        {
            ease = 0.4f + 0.6f * (fabsf(diff) / 30.0f);
            if (ease > 1.0f)
            {
                ease = 1.0f;
            }
            s_mz_angle += (diff > 0.0f ? step : -step) * ease;
            changed = true;
        }
    }
    else
    {
        float t = (now - s_mz_anim_t0) / (float)s_mz_move_ms;
        float e;

        if (t > 1.0f)
        {
            t = 1.0f;
        }
        if (s_mz_anim == MZ_BUMP)
        {
            e = sinf(t * 3.14159265f); /* 探出再弹回 */
        }
        else
        {
            e = t * t * (3.0f - 2.0f * t); /* smoothstep 缓入缓出 */
        }
        s_mz_px = s_mv_from_x + (s_mv_to_x - s_mv_from_x) * e;
        s_mz_py = s_mv_from_y + (s_mv_to_y - s_mv_from_y) * e;
        changed = true;
        if (t >= 1.0f)
        {
            mz_finish_move();
        }
    }

    if (changed)
    {
        mz_render();
    }
}

static void mz_tick_cb(lv_timer_t *t)
{
    uint32_t now;
    uint32_t dt;

    (void)t;
    now = lv_tick_get();
    dt = now - s_mz_last_ms;
    if (dt > 100)
    {
        dt = 100;
    }
    s_mz_last_ms = now;

    /* 出口标记闪烁：空闲时也周期性重绘 */
    s_mz_blink_ms += dt;
    if (s_mz_blink_ms >= 400)
    {
        s_mz_blink_ms -= 400;
        s_mz_blink = !s_mz_blink;
        if (s_mz_state == MZ_PLAYING && s_mz_anim == MZ_IDLE)
        {
            mz_render();
            return;
        }
    }
    mz_anim_step(dt);
}

/* ---------- 输入 ---------- */

void maze_setup(void)
{
    if (!s_mz_buf_inited)
    {
        LV_DRAW_BUF_INIT_STATIC(s_mz_decbuf);
        s_mz_img_dsc.data = s_mz_decbuf.data;
        s_mz_buf_inited = true;
    }
    if (!s_mz_bg_ready)
    {
        mz_build_bg();
        s_mz_bg_ready = true;
    }
    mz_register_decoder();

    s_mz_view = lv_image_create(s_stage_root);
    lv_image_set_src(s_mz_view, &s_mz_img_dsc);
    lv_obj_set_pos(s_mz_view, 0, 0);
    lv_obj_set_size(s_mz_view, SCR_W, SCR_H);
    lv_obj_remove_flag(s_mz_view, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(s_mz_view, LV_OBJ_FLAG_SCROLLABLE);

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

    mz_generate_map();
    s_mz_px = 1.5f;
    s_mz_py = 1.5f;
    s_mz_angle = (float)mz_face_open_dir() * 90.0f;
    s_mz_target = s_mz_angle;
    s_mz_steps = 0;
    s_mz_state = MZ_PLAYING;
    s_mz_anim = MZ_IDLE;
    s_mz_move_pending = false;
    s_mz_turn_pending = 0;
    s_mz_last_ms = lv_tick_get();

    mz_update_status();
    mz_render();

    s_timer = lv_timer_create(mz_tick_cb, 33, NULL);
}

void maze_left(void)
{
    if (s_mz_state != MZ_PLAYING)
    {
        return;
    }
    if (s_mz_anim == MZ_MOVE || s_mz_anim == MZ_BUMP)
    {
        s_mz_turn_pending -= 30;
        return;
    }
    s_mz_target -= 30.0f;
    if (s_mz_anim != MZ_TURN)
    {
        s_mz_anim = MZ_TURN;
    }
}

void maze_right(void)
{
    if (s_mz_state != MZ_PLAYING)
    {
        return;
    }
    if (s_mz_anim == MZ_MOVE || s_mz_anim == MZ_BUMP)
    {
        s_mz_turn_pending += 30;
        return;
    }
    s_mz_target += 30.0f;
    if (s_mz_anim != MZ_TURN)
    {
        s_mz_anim = MZ_TURN;
    }
}

void maze_center(void)
{
    if (s_mz_state == MZ_WON)
    {
        game_msg_set(&s_mz_msg, "");
        mz_generate_map();
        s_mz_px = 1.5f;
        s_mz_py = 1.5f;
        s_mz_angle = (float)mz_face_open_dir() * 90.0f;
        s_mz_target = s_mz_angle;
        s_mz_steps = 0;
        s_mz_state = MZ_PLAYING;
        s_mz_anim = MZ_IDLE;
        s_mz_move_pending = false;
        s_mz_turn_pending = 0;
        mz_update_status();
        mz_render();
        return;
    }

    if (s_mz_anim == MZ_MOVE || s_mz_anim == MZ_BUMP)
    {
        return;
    }
    if (s_mz_anim == MZ_TURN)
    {
        /* 转向中按前进：目标吸附到最近正方向，转完自动走 */
        s_mz_move_pending = true;
        s_mz_target = mz_snap_cardinal(s_mz_angle);
        return;
    }
    mz_try_move();
}
