/**
 * @file submain_nav.c
 * @brief 二级菜单横向分页（左页功能入口 / 右页游戏入口）
 *
 * 交互方式与手机主屏类似：用左右键在焦点控件间移动，
 * 焦点从第 6 个功能入口继续向右时进入第 2 页（游戏），
 * 从第 1 页最左再向左回绕到第 2 页末尾；页面切换用滚动动画完成。
 */

#include "submain_nav.h"

#include <stdint.h>

#define SUBMAIN_PAGE_W 384
#define SUBMAIN_PAGE_COUNT 2

static lv_obj_t *s_pages = NULL;
static lv_obj_t *s_dots[SUBMAIN_PAGE_COUNT] = {NULL, NULL};

static void submain_nav_show_page(int page, bool animate)
{
    if (page < 0)
    {
        page = 0;
    }
    if (page >= SUBMAIN_PAGE_COUNT)
    {
        page = SUBMAIN_PAGE_COUNT - 1;
    }

    if (s_pages != NULL)
    {
        lv_obj_scroll_to_x(s_pages, page * SUBMAIN_PAGE_W,
                           animate ? LV_ANIM_ON : LV_ANIM_OFF);
    }

    for (int i = 0; i < SUBMAIN_PAGE_COUNT; i++)
    {
        if (s_dots[i] == NULL)
        {
            continue;
        }
        lv_obj_set_style_bg_color(s_dots[i],
                                  lv_color_hex((i == page) ? 0xff000000U : 0xffffffffU), 0);
    }
}

static void submain_focus_cb(lv_event_t *e)
{
    int page = (int)(uintptr_t)lv_event_get_user_data(e);
    submain_nav_show_page(page, true);
}

void submain_nav_bind(lv_obj_t *pages, lv_obj_t *dot1, lv_obj_t *dot2)
{
    s_pages = pages;
    s_dots[0] = dot1;
    s_dots[1] = dot2;

    if (pages == NULL)
    {
        return;
    }

    for (uint32_t p = 0; p < SUBMAIN_PAGE_COUNT; p++)
    {
        lv_obj_t *page = lv_obj_get_child(pages, (int32_t)p);
        if (page == NULL)
        {
            continue;
        }
        uint32_t child_cnt = lv_obj_get_child_count(page);
        for (uint32_t i = 0; i < child_cnt; i++)
        {
            lv_obj_t *child = lv_obj_get_child(page, (int32_t)i);
            if (child == NULL)
            {
                continue;
            }
            if (lv_obj_has_flag(child, LV_OBJ_FLAG_CLICKABLE))
            {
                lv_obj_add_event_cb(child, submain_focus_cb, LV_EVENT_FOCUSED,
                                    (void *)(uintptr_t)p);
            }
        }
    }

    submain_nav_show_page(0, false);
}
