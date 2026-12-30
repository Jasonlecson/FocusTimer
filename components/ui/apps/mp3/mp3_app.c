#include "mp3_app.h"

#include "screens.h"
#include "ui_app_host.h"
#include "ui_nav.h"

static const ui_app_desc_t s_mp3_app = {
    .name = "mp3",
    .keys = UI_APP_KEYS_FOCUS,
    .keep_screen = false,
};

void mp3_app_open(void)
{
    lv_obj_t *screen = ui_screen_ensure(SCREEN_ID_MP3);
    ui_app_open(&s_mp3_app, screen);
}
