#include "power_setting_app.h"

#include "screens.h"
#include "ui_app_host.h"
#include "ui_nav.h"

static const ui_app_desc_t s_power_setting_app = {
    .name = "power_setting",
    .keys = UI_APP_KEYS_FOCUS,
    .keep_screen = false,
};

void power_setting_app_open(void)
{
    lv_obj_t *screen = ui_screen_ensure(SCREEN_ID_POWER_SETTING);
    ui_app_open(&s_power_setting_app, screen);
}
