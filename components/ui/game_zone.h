#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 打开并直接进入指定小游戏
 *
 * @param game_index 0=打砖块 1=Flappy Bird 2=记忆翻牌 3=单词四选一
 *
 * 必须在 LVGL 任务上下文（或持有 lvgl_api_lock 时）调用。
 * 内部自行注册左右键/中键短按/长按回调；中键长按退出时注销并返回二级菜单。
 */
void game_zone_open(int game_index);

#ifdef __cplusplus
}
#endif
