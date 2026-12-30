#include "games_app.h"

#include "game_zone.h"
#include "ui_app_host.h"

static const ui_app_desc_t s_games_app = {
    .name = "games",
    .keys = UI_APP_KEYS_TAKEOVER,
    .keep_screen = true,
    .center_on_press = true,
    .on_leave = game_zone_leave,
    .on_left = game_zone_handle_left,
    .on_right = game_zone_handle_right,
    .on_center = game_zone_handle_center,
};

void games_app_open(int game_index)
{
    game_zone_open(game_index);
    ui_app_open(&s_games_app, game_zone_get_screen());
}
