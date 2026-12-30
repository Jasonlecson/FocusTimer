#include "vocabulary_app.h"

#include "screens.h"
#include "ui_app_host.h"
#include "ui_nav.h"
#include "vocabulary_screen_calls.h"

static const ui_app_desc_t s_vocabulary_app = {
    .name = "vocabulary",
    .keys = UI_APP_KEYS_TAKEOVER,
    .keep_screen = false,
    .center_on_press = false,
    .on_leave = NULL,
    .on_left = vocabulary_answer_unknown,
    .on_right = vocabulary_answer_known,
    .on_center = vocabulary_handle_center,
};

void vocabulary_app_open(void)
{
    lv_obj_t *screen = ui_screen_ensure(SCREEN_ID_VOCABULARY);
    ui_app_open(&s_vocabulary_app, screen);
}
