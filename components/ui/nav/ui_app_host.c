#include "ui_app_host.h"

#include "lvgl_indev.h"
#include "message_screen_calls.h"
#include "screens.h"
#include "ui_nav.h"

static const ui_app_desc_t *s_app = NULL;

static void ui_app_clear_keys(void)
{
    lvgl_indev_register_long_press_cb(NULL);
    lvgl_indev_register_short_press_cb(NULL);
    lvgl_indev_register_center_down_cb(NULL);
    lvgl_indev_set_lr_action_screen(NULL, NULL, NULL);
}

static void ui_app_long_press_cb(void)
{
    ui_app_close();
}

void ui_app_open(const ui_app_desc_t *app, lv_obj_t *screen)
{
    if (app == NULL || screen == NULL)
    {
        return;
    }

    s_app = app;
    ui_app_clear_keys();
    lvgl_indev_register_long_press_cb(ui_app_long_press_cb);

    if (app->keys == UI_APP_KEYS_TAKEOVER)
    {
        lvgl_indev_set_lr_action_screen(screen, app->on_left, app->on_right);
        if (app->center_on_press)
        {
            lvgl_indev_register_center_down_cb(app->on_center);
        }
        else
        {
            lvgl_indev_register_short_press_cb(app->on_center);
        }
    }

    lv_screen_load_anim(screen, LV_SCREEN_LOAD_ANIM_OVER_LEFT, 80, 0, false);
}

void ui_app_close(void)
{
    const ui_app_desc_t *app = s_app;

    if (app == NULL)
    {
        return;
    }
    if (message_screen_is_modal_active())
    {
        return;
    }

    s_app = NULL;
    if (app->on_leave != NULL)
    {
        app->on_leave();
    }
    ui_app_clear_keys();

    (void)ui_screen_ensure(SCREEN_ID_SUB_MAIN);
    if (objects.sub_main == NULL)
    {
        return;
    }

    if (app->keep_screen)
    {
        lv_screen_load_anim(objects.sub_main, LV_SCREEN_LOAD_ANIM_MOVE_RIGHT, 80, 0, false);
    }
    else
    {
        ui_nav_to(SCREEN_ID_SUB_MAIN, LV_SCREEN_LOAD_ANIM_MOVE_RIGHT, 80, true);
    }
}

bool ui_app_is_open(void)
{
    return s_app != NULL;
}

void ui_app_round_btn(lv_obj_t *btn, int radius)
{
    if (btn == NULL)
    {
        return;
    }

    lv_obj_set_style_radius(btn, radius, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(btn, radius, LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_radius(btn, radius, LV_PART_MAIN | LV_STATE_FOCUS_KEY);
    lv_obj_set_style_radius(btn, radius, LV_PART_MAIN | LV_STATE_PRESSED);
}
