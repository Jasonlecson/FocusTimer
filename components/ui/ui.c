#include "ui.h"
#include "screens.h"
#include "ui_nav.h"
#include "images.h"
#include "actions.h"
#include "vars.h"

#include <string.h>

void loadScreen(enum ScreensEnum screenId)
{
    ui_nav_to(screenId, LV_SCREEN_LOAD_ANIM_FADE_IN, 150, false);
}

void ui_init(void)
{
    ui_nav_init();
    loadScreen(SCREEN_ID_START);
}

void ui_tick(void)
{
    tick_screen_by_id(SCREEN_ID_MAIN);
}
