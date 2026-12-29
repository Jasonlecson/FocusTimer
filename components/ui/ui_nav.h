#ifndef UI_NAV_H
#define UI_NAV_H

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"
#include "screens.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 初始化 UI 主题并创建常驻的主界面
 *
 * 只创建主界面（main），其余界面按需在首次进入时创建。
 * 必须在 LVGL 任务上下文（或持有 lvgl_api_lock）中调用。
 */
void ui_nav_init(void);

/**
 * @brief 确保指定界面已创建，未创建时调用对应 create_screen_xxx()
 *
 * @return 界面根对象；未知 screen_id 返回 NULL
 */
lv_obj_t *ui_screen_ensure(enum ScreensEnum screen_id);

/**
 * @brief 切换到指定界面（按需创建目标界面）
 *
 * @param screen_id   目标界面
 * @param anim        切换动画
 * @param time_ms     动画时长（ms）
 * @param release_old 切换完成后是否删除旧界面（主界面与弹窗受保护，不会被删除）
 *
 * 旧界面在 UNLOAD_START/UNLOADED 事件中完成数据保存与任务停止，
 * 动画结束后由 LVGL 自动删除，同时清除 objects 中属于该界面的指针
 * 并让输入层的焦点缓存失效。
 */
void ui_nav_to(enum ScreensEnum screen_id, lv_screen_load_anim_t anim, uint32_t time_ms, bool release_old);

#ifdef __cplusplus
}
#endif

#endif /* UI_NAV_H */
