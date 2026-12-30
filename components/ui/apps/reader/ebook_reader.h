#ifndef EBOOK_READER_H
#define EBOOK_READER_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 打开 TXT 电子书阅读界面（书单 -> 阅读）
 *
 * 扫描 TF 卡 /sdcard/books（没有则 /sdcard）下的 .txt 文件（UTF-8 编码），
 * 固定 16px 字库、每页 7 行。左/右键翻页或选书，中键短按打开/返回书单，
 * 中键长按退出阅读器返回二级菜单。必须在 LVGL 任务上下文调用。
 */
void ebook_reader_open(void);
lv_obj_t *ebook_reader_get_screen(void);
void ebook_reader_handle_left(void);
void ebook_reader_handle_right(void);
void ebook_reader_handle_center(void);
void ebook_reader_leave(void);

#ifdef __cplusplus
}
#endif

#endif /* EBOOK_READER_H */
