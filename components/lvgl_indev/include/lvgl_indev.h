#pragma once

#include "lvgl.h"

typedef void (*lvgl_indev_long_press_cb_t)(void);
typedef void (*lvgl_indev_short_press_cb_t)(void);
typedef void (*lvgl_indev_lr_action_cb_t)(void);

void lvgl_indev_init();
void lvgl_indev_invalidate_screen(lv_obj_t *screen);
void lvgl_indev_register_long_press_cb(lvgl_indev_long_press_cb_t cb);
/**
 * @brief 注册中键短按回调
 *
 * 注册后，中键短按不再作为 LVGL 焦点控件的点击事件，
 * 而是直接调用 cb；长按仍走长按回调。传 NULL 可取消注册。
 */
void lvgl_indev_register_short_press_cb(lvgl_indev_short_press_cb_t cb);
/**
 * @brief 注册中键按下立即回调（用于需要零延迟响应的场景，如游戏）
 *
 * 与短按回调不同，cb 在中键按下后下一次 LVGL 输入轮询时即被调用，
 * 不必等到松手；长按回调仍按原逻辑在 1 秒后触发。
 * 注册后中键短按不再走短按回调/LVGL 点击，因此应与短按回调互斥使用。
 * 传 NULL 可取消注册。
 */
void lvgl_indev_register_center_down_cb(lvgl_indev_short_press_cb_t cb);
/**
 * @brief 注册左右键直接动作屏幕
 *
 * 注册后，当该屏幕处于活动状态时，左右键不再控制焦点导航，
 * 而是直接调用 left_cb / right_cb。
 * 传 NULL 可取消注册。
 */
void lvgl_indev_set_lr_action_screen(lv_obj_t *screen,
                                     lvgl_indev_lr_action_cb_t left_cb,
                                     lvgl_indev_lr_action_cb_t right_cb);
void aw_touch_key_event_cb(uint8_t key_index, bool pressed, void *user_ctx);