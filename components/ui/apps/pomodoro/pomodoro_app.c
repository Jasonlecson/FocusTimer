#include "pomodoro_app.h"

#include "screens.h"
#include "ui_app_host.h"
#include "ui_nav.h"

static const ui_app_desc_t s_pomodoro_app = {
    .name = "pomodoro",
    .keys = UI_APP_KEYS_FOCUS,
    .keep_screen = false,
};

void pomodoro_app_open(void)
{
    lv_obj_t *screen = ui_screen_ensure(SCREEN_ID_POMODORO);
    ui_app_open(&s_pomodoro_app, screen);
}
