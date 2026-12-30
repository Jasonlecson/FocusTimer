#include "data_sync_app.h"

#include "screens.h"
#include "ui_app_host.h"
#include "ui_nav.h"

static const ui_app_desc_t s_data_sync_app = {
    .name = "data_sync",
    .keys = UI_APP_KEYS_FOCUS,
    .keep_screen = false,
};

void data_sync_app_open(void)
{
    lv_obj_t *screen = ui_screen_ensure(SCREEN_ID_DATA_SYNC);
    ui_app_open(&s_data_sync_app, screen);
}
