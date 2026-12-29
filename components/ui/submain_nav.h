#pragma once

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 绑定二级菜单的横向分页容器与页面指示点
 *
 * pages 为 384x168 横向滚动容器，内含两页各 384 宽的子容器：
 *  - 第 0 页（x=0）：原有 6 个功能入口
 *  - 第 1 页（x=384）：4 个游戏入口
 *
 * 绑定后会给两页中所有可点击控件挂上 LV_EVENT_FOCUSED 回调：
 * 焦点进入哪一页，容器就平滑滚动到哪一页，并同步更新两个指示点颜色。
 */
void submain_nav_bind(lv_obj_t *pages, lv_obj_t *dot1, lv_obj_t *dot2, lv_obj_t *page_label);

#ifdef __cplusplus
}
#endif
