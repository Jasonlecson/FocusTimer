#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "fonts.h"
#include "lvgl.h"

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
    VIEW_MAZE,
} game_view_t;

extern lv_obj_t *s_stage_root;
extern lv_timer_t *s_timer;

typedef struct
{
    lv_obj_t *card;
    lv_obj_t *label;
} game_msg_t;

lv_obj_t *make_root(lv_obj_t *parent);
lv_obj_t *make_rect(lv_obj_t *parent, int x, int y, int w, int h);
lv_obj_t *make_tile(lv_obj_t *parent, int x, int y, int w, int h);
lv_obj_t *make_label(lv_obj_t *parent, int x, int y, int w, int h,
                     const lv_font_t *font, uint32_t color, const char *text);
void make_hline(lv_obj_t *parent, int y);
void make_msg_card(lv_obj_t *parent, game_msg_t *msg, int y);
void game_msg_set(game_msg_t *msg, const char *text);
void set_tile_inverted(lv_obj_t *tile, lv_obj_t *label, bool inverted);
void enter_game(game_view_t view);

void breakout_setup(void);
void breakout_left(void);
void breakout_right(void);
void breakout_center(void);

void flappy_setup(void);
void flappy_left(void);
void flappy_right(void);
void flappy_center(void);

void memory_setup(void);
void memory_left(void);
void memory_right(void);
void memory_center(void);

void vocab_setup(void);
void vocab_left(void);
void vocab_right(void);
void vocab_center(void);

void maze_setup(void);
void maze_left(void);
void maze_right(void);
void maze_center(void);
