#pragma once

#include <stdbool.h>

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    UI_APP_KEYS_FOCUS = 0,
    UI_APP_KEYS_TAKEOVER,
} ui_app_keys_t;

typedef struct
{
    const char *name;
    ui_app_keys_t keys;
    bool keep_screen;
    bool center_on_press;
    void (*on_leave)(void);
    void (*on_left)(void);
    void (*on_right)(void);
    void (*on_center)(void);
} ui_app_desc_t;

/**
 * @brief 打开一个 APP
 *
 * 注册统一的中键长按退出；接管型 APP 同时接管左右键和中键。
 * 切到目标屏幕时保留二级菜单，返回后光标仍停在原图标。
 * 必须在 LVGL 任务上下文（或持有 lvgl_api_lock）中调用。
 */
void ui_app_open(const ui_app_desc_t *app, lv_obj_t *screen);

/**
 * @brief 关闭当前 APP 并回到二级菜单
 *
 * 先执行 on_leave，再注销按键回调。焦点型 EEZ 屏幕会被释放；
 * 游戏和阅读的常驻屏幕会保留。
 */
void ui_app_close(void);

bool ui_app_is_open(void);

/** 给按钮设置统一圆角，覆盖默认/焦点/按下三种状态。 */
void ui_app_round_btn(lv_obj_t *btn, int radius);

#ifdef __cplusplus
}
#endif
