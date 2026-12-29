/**
 * @file ebook_reader.c
 * @brief TXT 电子书阅读器（MVP）
 *
 * - 只扫描 TF 卡 /sdcard/books（不存在则 /sdcard）根目录下的 .txt 文件
 * - 文本编码仅支持 UTF-8（可带 BOM）
 * - 使用 16px GB2312 全集点阵字库 ui_font_reader_16，每页固定 7 行（行高 21px）
 * - 阅读页：左键上一页，右键下一页，中键短按返回书单，中键长按退出回二级菜单图标页
 * - 书单页：左右键选书，中键短按打开，中键长按退出回二级菜单图标页
 * - 进入阅读器时若有上次阅读记录，直接打开该书并恢复页码；阅读进度存 NVS
 *
 * 所有回调均在 LVGL 任务上下文中执行（此时 lvgl_api_lock 已被持有），
 * 不能再次加锁；文件读写通过共享 SPI 锁与屏幕刷新互斥。
 */

#include "ebook_reader.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>

#include "freertos/FreeRTOS.h"
#include "esp_log.h"
#include "fonts.h"
#include "lvgl.h"
#include "lvgl_indev.h"
#include "nvs_storage.h"
#include "screens.h"
#include "spi_shared_lock.h"
#include "styles.h"

static const char *TAG = "ebook";

#define SCR_W 384
#define SCR_H 168
#define CONTENT_X 8
#define CONTENT_Y 21
#define CONTENT_W (SCR_W - 2 * CONTENT_X)
#define PAGE_BUF_SIZE 1024
#define IO_BUF_SIZE 512

#define EBOOK_MAX_BOOKS 16
#define EBOOK_NAME_LEN 64
#define EBOOK_PATH_LEN 128
#define EBOOK_MAX_PAGES 4096

typedef enum
{
    VIEW_LIST = 0,
    VIEW_READ,
    VIEW_MSG,
} ebook_view_t;

/* ========== 界面对象 ========== */
static lv_obj_t *s_screen = NULL;
static lv_obj_t *s_list_root = NULL;
static lv_obj_t *s_read_root = NULL;
static lv_obj_t *s_msg_root = NULL;
static lv_obj_t *s_book_label = NULL;
static lv_obj_t *s_index_label = NULL;
static lv_obj_t *s_header_label = NULL;
static lv_obj_t *s_content_label = NULL;
static lv_obj_t *s_msg_title_label = NULL;
static lv_obj_t *s_msg_body_label = NULL;

/* ========== 书单状态 ========== */
static char s_book_names[EBOOK_MAX_BOOKS][EBOOK_NAME_LEN];
static int s_book_count = 0;
static int s_list_sel = 0;
static char s_dir_path[EBOOK_PATH_LEN];
static ebook_view_t s_view = VIEW_MSG;

/* ========== 阅读状态 ========== */
static FILE *s_file = NULL;
static uint32_t s_file_size = 0;
static char s_page_buf[PAGE_BUF_SIZE];
static uint32_t *s_page_offsets = NULL;
static uint32_t s_page_cap = 0;
static uint32_t s_page_count = 0;
static uint32_t s_page_index = 0;
static uint32_t s_next_offset = 0;
static bool s_has_next = false;
static int s_current_index = -1;

/* ========== 文件读缓冲 ========== */
static uint8_t s_io_buf[IO_BUF_SIZE];
static size_t s_io_len = 0;
static size_t s_io_pos = 0;
static uint32_t s_io_next_off = 0;

/* ========== 基础控件 ========== */

static lv_obj_t *make_root(lv_obj_t *parent)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, 0, 0);
    lv_obj_set_size(o, SCR_W, SCR_H);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    return o;
}

static lv_obj_t *make_label(lv_obj_t *parent, int x, int y, int w, int h, const char *text)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_pos(l, x, y);
    lv_obj_set_size(l, w, h);
    lv_obj_set_style_text_font(l, &ui_font_reader_16, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(0xff000000U), 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(l, text);
    return l;
}

static void set_view(ebook_view_t view)
{
    s_view = view;

    if (s_list_root != NULL)
    {
        if (view == VIEW_LIST) lv_obj_remove_flag(s_list_root, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_list_root, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_read_root != NULL)
    {
        if (view == VIEW_READ) lv_obj_remove_flag(s_read_root, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_read_root, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_msg_root != NULL)
    {
        if (view == VIEW_MSG) lv_obj_remove_flag(s_msg_root, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_msg_root, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ensure_screen(void)
{
    if (s_screen != NULL)
    {
        return;
    }

    s_screen = lv_obj_create(0);
    lv_obj_set_pos(s_screen, 0, 0);
    lv_obj_set_size(s_screen, SCR_W, SCR_H);
    add_style_screen_style_dark(s_screen);

    /* 书单页 */
    s_list_root = make_root(s_screen);
    make_label(s_list_root, 0, 8, SCR_W, 22, "电子书");
    s_book_label = make_label(s_list_root, 12, 44, SCR_W - 24, 28, "");
    lv_label_set_long_mode(s_book_label, LV_LABEL_LONG_DOT);
    s_index_label = make_label(s_list_root, 0, 78, SCR_W, 22, "");
    make_label(s_list_root, 0, 142, SCR_W, 22, "左右键选择  中键打开  长按退出");

    /* 阅读页 */
    s_read_root = make_root(s_screen);
    s_header_label = make_label(s_read_root, 0, 0, SCR_W, 21, "");
    s_content_label = make_label(s_read_root, CONTENT_X, CONTENT_Y, CONTENT_W, SCR_H - CONTENT_Y, "");
    lv_obj_set_style_text_align(s_content_label, LV_TEXT_ALIGN_LEFT, 0);
    lv_label_set_long_mode(s_content_label, LV_LABEL_LONG_CLIP);
    lv_label_set_text_static(s_content_label, "");

    /* 提示页 */
    s_msg_root = make_root(s_screen);
    s_msg_title_label = make_label(s_msg_root, 0, 34, SCR_W, 24, "");
    s_msg_body_label = make_label(s_msg_root, 0, 64, SCR_W, 56, "");
    make_label(s_msg_root, 0, 142, SCR_W, 22, "中键重试  长按退出");

    set_view(VIEW_MSG);
}

static void show_message(const char *title, const char *body)
{
    lv_label_set_text(s_msg_title_label, title);
    lv_label_set_text(s_msg_body_label, body);
    set_view(VIEW_MSG);
}

/* ========== 书单扫描 ========== */

static bool has_txt_extension(const char *name)
{
    size_t len = strlen(name);
    if (len < 5)
    {
        return false;
    }
    const char *ext = name + len - 4;
    return ext[0] == '.' &&
           (ext[1] == 't' || ext[1] == 'T') &&
           (ext[2] == 'x' || ext[2] == 'X') &&
           (ext[3] == 't' || ext[3] == 'T');
}

static int compare_names(const void *a, const void *b)
{
    return strcmp((const char *)a, (const char *)b);
}

static bool scan_directory(const char *dir)
{
    if (!spi_shared_lock_take(portMAX_DELAY))
    {
        return false;
    }

    DIR *d = opendir(dir);
    if (d == NULL)
    {
        spi_shared_lock_give();
        return false;
    }

    int count = 0;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL)
    {
        if (ent->d_name[0] == '.')
        {
            continue;
        }
        if (!has_txt_extension(ent->d_name))
        {
            continue;
        }
        if (count >= EBOOK_MAX_BOOKS)
        {
            ESP_LOGW(TAG, "Too many txt files, max=%d", EBOOK_MAX_BOOKS);
            break;
        }
        if (strlen(ent->d_name) >= EBOOK_NAME_LEN)
        {
            ESP_LOGW(TAG, "Skip long name: %s", ent->d_name);
            continue;
        }
        strcpy(s_book_names[count], ent->d_name);
        count++;
    }
    closedir(d);
    spi_shared_lock_give();

    if (count <= 0)
    {
        return false;
    }

    (void)snprintf(s_dir_path, sizeof(s_dir_path), "%s", dir);
    s_book_count = count;
    qsort(s_book_names, (size_t)count, sizeof(s_book_names[0]), compare_names);
    return true;
}

static void refresh_list_ui(void)
{
    if (s_book_count <= 0)
    {
        show_message("未找到TXT电子书",
                     "请把 UTF-8 编码的 .txt 文件\n放到 TF 卡的 books 目录");
        return;
    }
    if (s_list_sel < 0)
    {
        s_list_sel = 0;
    }
    if (s_list_sel >= s_book_count)
    {
        s_list_sel = s_book_count - 1;
    }

    lv_label_set_text_static(s_book_label, s_book_names[s_list_sel]);
    lv_label_set_text_fmt(s_index_label, "第 %d / %d 本", s_list_sel + 1, s_book_count);
    set_view(VIEW_LIST);
}

/* ========== 文件读取与分页 ========== */

static void unlock_and_close(FILE *f)
{
    if (f == NULL)
    {
        return;
    }
    if (spi_shared_lock_take(portMAX_DELAY))
    {
        fclose(f);
        spi_shared_lock_give();
    }
    else
    {
        fclose(f);
    }
}

static void reader_close_file(void)
{
    if (s_file != NULL)
    {
        unlock_and_close(s_file);
        s_file = NULL;
    }
    s_file_size = 0;
    s_page_count = 0;
    s_page_index = 0;
    s_next_offset = 0;
    s_has_next = false;
    s_current_index = -1;
}

/** @brief 保存当前书与页码到 NVS，下次进入直接续读 */
static void reader_save_progress(void)
{
    if (s_current_index < 0 || s_current_index >= s_book_count)
    {
        return;
    }
    nvs_storage_ebook_progress_t prog;
    memset(&prog, 0, sizeof(prog));
    (void)snprintf(prog.book, sizeof(prog.book), "%s", s_book_names[s_current_index]);
    prog.page = s_page_index;
    esp_err_t err = nvs_storage_save_ebook_progress(&prog);
    if (err != ESP_OK)
    {
        ESP_LOGW(TAG, "save progress failed: %s", esp_err_to_name(err));
    }
}

static void reader_free_offsets(void)
{
    free(s_page_offsets);
    s_page_offsets = NULL;
    s_page_cap = 0;
    s_page_count = 0;
    s_page_index = 0;
}

static bool ensure_page_cap(uint32_t need)
{
    if (need <= s_page_cap)
    {
        return true;
    }
    if (need > EBOOK_MAX_PAGES)
    {
        return false;
    }
    uint32_t new_cap = (s_page_cap == 0) ? 64 : s_page_cap * 2;
    while (new_cap < need)
    {
        new_cap *= 2;
    }
    if (new_cap > EBOOK_MAX_PAGES)
    {
        new_cap = EBOOK_MAX_PAGES;
    }
    uint32_t *p = (uint32_t *)realloc(s_page_offsets, (size_t)new_cap * sizeof(uint32_t));
    if (p == NULL)
    {
        return false;
    }
    s_page_offsets = p;
    s_page_cap = new_cap;
    return true;
}

static void io_seek(uint32_t offset)
{
    fseek(s_file, (long)offset, SEEK_SET);
    s_io_len = 0;
    s_io_pos = 0;
    s_io_next_off = offset;
}

static int io_getc(void)
{
    if (s_io_pos >= s_io_len)
    {
        s_io_len = fread(s_io_buf, 1, IO_BUF_SIZE, s_file);
        s_io_pos = 0;
        if (s_io_len == 0)
        {
            return -1;
        }
    }
    s_io_next_off++;
    return (int)s_io_buf[s_io_pos++];
}

static int io_read_utf8(uint32_t *start_offset)
{
    *start_offset = s_io_next_off;
    int c = io_getc();
    if (c < 0)
    {
        return -1;
    }
    if (c < 0x80)
    {
        return c;
    }

    int n = 0;
    uint32_t cp = 0;
    uint32_t min_cp = 0;
    if ((c & 0xE0) == 0xC0)
    {
        n = 1;
        cp = (uint32_t)(c & 0x1F);
        min_cp = 0x80;
    }
    else if ((c & 0xF0) == 0xE0)
    {
        n = 2;
        cp = (uint32_t)(c & 0x0F);
        min_cp = 0x800;
    }
    else if ((c & 0xF8) == 0xF0)
    {
        n = 3;
        cp = (uint32_t)(c & 0x07);
        min_cp = 0x10000;
    }
    else
    {
        return 0xFFFD;
    }

    for (int i = 0; i < n; i++)
    {
        int b = io_getc();
        if (b < 0)
        {
            return -1;
        }
        if ((b & 0xC0) != 0x80)
        {
            return 0xFFFD;
        }
        cp = (cp << 6) | (uint32_t)(b & 0x3F);
    }
    if (cp < min_cp || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
    {
        return 0xFFFD;
    }
    return (int)cp;
}

static bool page_append_cp(uint32_t cp, size_t *len)
{
    size_t need;
    if (cp < 0x80) need = 1;
    else if (cp < 0x800) need = 2;
    else if (cp < 0x10000) need = 3;
    else need = 4;

    if (*len + need + 1 >= PAGE_BUF_SIZE)
    {
        return false;
    }

    if (need == 1)
    {
        s_page_buf[(*len)++] = (char)cp;
    }
    else if (need == 2)
    {
        s_page_buf[(*len)++] = (char)(0xC0 | (cp >> 6));
        s_page_buf[(*len)++] = (char)(0x80 | (cp & 0x3F));
    }
    else if (need == 3)
    {
        s_page_buf[(*len)++] = (char)(0xE0 | (cp >> 12));
        s_page_buf[(*len)++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        s_page_buf[(*len)++] = (char)(0x80 | (cp & 0x3F));
    }
    else
    {
        s_page_buf[(*len)++] = (char)(0xF0 | (cp >> 18));
        s_page_buf[(*len)++] = (char)(0x80 | ((cp >> 12) & 0x3F));
        s_page_buf[(*len)++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        s_page_buf[(*len)++] = (char)(0x80 | (cp & 0x3F));
    }
    return true;
}

/**
 * @brief 从文件 start_offset 开始排一页文本
 *
 * 按 16px 字体真实字宽换行；每页行数 = (SCR_H - CONTENT_Y) / line_height = 7 行。
 * 结果写入 s_page_buf，下一页起始偏移写入 s_next_offset / s_has_next。
 */
static bool reader_build_page(uint32_t start_offset)
{
    if (s_file == NULL)
    {
        return false;
    }

    const int line_h = lv_font_get_line_height(&ui_font_reader_16);
    const int max_lines = (SCR_H - CONTENT_Y) / line_h;
    if (line_h <= 0 || max_lines < 1)
    {
        return false;
    }

    if (!spi_shared_lock_take(portMAX_DELAY))
    {
        return false;
    }

    io_seek(start_offset);

    int line = 0;
    int col_w = 0;
    size_t len = 0;
    uint32_t next_off = start_offset;
    bool first_cp = (start_offset == 0);
    uint16_t space_w = lv_font_get_glyph_width(&ui_font_reader_16, ' ', ' ');
    if (space_w == 0)
    {
        space_w = 8;
    }

    while (line < max_lines)
    {
        uint32_t cp_start = 0;
        int cp = io_read_utf8(&cp_start);
        if (cp < 0)
        {
            next_off = s_file_size;
            break;
        }
        if (first_cp && cp == 0xFEFF)
        {
            first_cp = false;
            continue;
        }
        first_cp = false;

        if (cp == '\r')
        {
            continue;
        }
        if (cp == '\n')
        {
            if (line == max_lines - 1)
            {
                next_off = s_io_next_off;
                break;
            }
            if (!page_append_cp('\n', &len))
            {
                next_off = cp_start;
                break;
            }
            line++;
            col_w = 0;
            continue;
        }
        if (cp == '\t' || cp < 0x20)
        {
            cp = ' ';
        }

        uint16_t w = lv_font_get_glyph_width(&ui_font_reader_16, (uint32_t)cp, 0);
        if (w == 0)
        {
            w = space_w;
        }

        if (col_w > 0 && col_w + (int)w > CONTENT_W)
        {
            if (line == max_lines - 1)
            {
                next_off = cp_start;
                break;
            }
            if (!page_append_cp('\n', &len))
            {
                next_off = cp_start;
                break;
            }
            line++;
            col_w = 0;
        }

        if (!page_append_cp((uint32_t)cp, &len))
        {
            next_off = cp_start;
            break;
        }
        col_w += (int)w;
        next_off = s_io_next_off;
    }

    spi_shared_lock_give();

    s_page_buf[len] = '\0';
    if (next_off >= s_file_size)
    {
        s_next_offset = s_file_size;
        s_has_next = false;
    }
    else
    {
        s_next_offset = next_off;
        s_has_next = true;
    }
    return true;
}

static bool reader_open_book(int index)
{
    reader_close_file();
    reader_free_offsets();

    if (index < 0 || index >= s_book_count)
    {
        return false;
    }

    char path[EBOOK_PATH_LEN];
    int n = snprintf(path, sizeof(path), "%s/%s", s_dir_path, s_book_names[index]);
    if (n <= 0 || n >= (int)sizeof(path))
    {
        return false;
    }

    if (!spi_shared_lock_take(portMAX_DELAY))
    {
        return false;
    }
    FILE *f = fopen(path, "rb");
    if (f == NULL)
    {
        spi_shared_lock_give();
        ESP_LOGW(TAG, "open failed: %s", path);
        return false;
    }
    if (fseek(f, 0, SEEK_END) != 0)
    {
        spi_shared_lock_give();
        unlock_and_close(f);
        return false;
    }
    long sz = ftell(f);
    spi_shared_lock_give();

    if (sz <= 0)
    {
        unlock_and_close(f);
        return false;
    }

    s_file = f;
    s_file_size = (uint32_t)sz;
    s_current_index = index;

    if (!ensure_page_cap(1))
    {
        reader_close_file();
        return false;
    }
    s_page_count = 1;
    s_page_index = 0;
    s_page_offsets[0] = 0;

    /* 续读：同一本书从上次保存的页码开始，其它书从头开始 */
    uint32_t target_page = 0;
    nvs_storage_ebook_progress_t prog;
    if (nvs_storage_load_ebook_progress(&prog) == ESP_OK &&
        strcmp(prog.book, s_book_names[index]) == 0)
    {
        target_page = prog.page;
        if (target_page >= EBOOK_MAX_PAGES)
        {
            target_page = EBOOK_MAX_PAGES - 1;
        }
    }

    if (!reader_build_page(0))
    {
        reader_close_file();
        return false;
    }

    /* 分页是确定性的：顺序翻到目标页，顺便重建页码偏移，保证可往前翻 */
    while (s_page_index < target_page && s_has_next)
    {
        uint32_t next_start = s_next_offset;
        uint32_t new_index = s_page_index + 1;
        if (new_index >= EBOOK_MAX_PAGES || !ensure_page_cap(new_index + 1))
        {
            break;
        }
        s_page_offsets[new_index] = next_start;
        s_page_count = new_index + 1;
        uint32_t prev_index = s_page_index;
        s_page_index = new_index;
        if (!reader_build_page(next_start))
        {
            s_page_index = prev_index;
            break;
        }
    }

    ESP_LOGI(TAG, "open book: %s (%lu bytes), resume page %lu/%lu",
             s_book_names[index], (unsigned long)s_file_size,
             (unsigned long)(s_page_index + 1), (unsigned long)s_page_count);
    reader_save_progress();
    return true;
}

static void update_reading_ui(void)
{
    if (s_page_index >= s_page_count || s_file_size == 0)
    {
        return;
    }
    uint32_t percent = (uint32_t)(((uint64_t)s_page_offsets[s_page_index] * 100ULL) / s_file_size);
    if (percent > 100)
    {
        percent = 100;
    }
    lv_label_set_text_fmt(s_header_label, "第 %lu 页  %lu%%",
                          (unsigned long)(s_page_index + 1), (unsigned long)percent);
    lv_label_set_text_static(s_content_label, s_page_buf);
    set_view(VIEW_READ);
}

static void reader_page_next(void)
{
    if (!s_has_next)
    {
        return;
    }

    uint32_t next_start = s_next_offset;
    uint32_t new_index = s_page_index + 1;
    if (new_index >= EBOOK_MAX_PAGES)
    {
        show_message("已到阅读上限", "本书页数超过阅读器缓存上限");
        return;
    }
    if (!ensure_page_cap(new_index + 1))
    {
        show_message("内存不足", "无法缓存更多页码");
        return;
    }
    if (new_index >= s_page_count)
    {
        s_page_offsets[new_index] = next_start;
        s_page_count = new_index + 1;
    }

    s_page_index = new_index;
    if (!reader_build_page(s_page_offsets[s_page_index]))
    {
        s_page_index--;
        return;
    }
    update_reading_ui();
    reader_save_progress();
}

static void reader_page_prev(void)
{
    if (s_page_index == 0)
    {
        return;
    }
    s_page_index--;
    if (!reader_build_page(s_page_offsets[s_page_index]))
    {
        s_page_index++;
        return;
    }
    update_reading_ui();
    reader_save_progress();
}

/* ========== 按键回调 ========== */

static void editor_left_cb(void)
{
    if (s_view == VIEW_LIST && s_book_count > 0)
    {
        s_list_sel = (s_list_sel + s_book_count - 1) % s_book_count;
        refresh_list_ui();
    }
    else if (s_view == VIEW_READ)
    {
        reader_page_prev();
    }
}

static void editor_right_cb(void)
{
    if (s_view == VIEW_LIST && s_book_count > 0)
    {
        s_list_sel = (s_list_sel + 1) % s_book_count;
        refresh_list_ui();
    }
    else if (s_view == VIEW_READ)
    {
        reader_page_next();
    }
}

static void load_book_list(void)
{
    reader_close_file();
    reader_free_offsets();
    s_book_count = 0;
    s_list_sel = 0;

    if (!scan_directory("/sdcard/books"))
    {
        (void)scan_directory("/sdcard");
    }
    refresh_list_ui();
}

static void editor_center_cb(void)
{
    if (s_view == VIEW_LIST)
    {
        if (s_book_count <= 0)
        {
            load_book_list();
            return;
        }
        if (reader_open_book(s_list_sel))
        {
            update_reading_ui();
        }
        else
        {
            show_message("无法打开电子书", "文件为空、读取失败\n或不是有效文本");
        }
    }
    else if (s_view == VIEW_READ)
    {
        reader_save_progress();
        reader_close_file();
        refresh_list_ui();
    }
    else
    {
        load_book_list();
    }
}

static void leave_reader(void);
static void editor_long_cb(void)
{
    leave_reader();
}

/* ========== 进入与退出 ========== */

/** @brief 有上次阅读记录则直接续读，否则显示书单 */
static void open_last_read_or_list(void)
{
    load_book_list();
    if (s_book_count <= 0)
    {
        return;
    }

    nvs_storage_ebook_progress_t prog;
    if (nvs_storage_load_ebook_progress(&prog) != ESP_OK)
    {
        return;
    }
    for (int i = 0; i < s_book_count; i++)
    {
        if (strcmp(s_book_names[i], prog.book) != 0)
        {
            continue;
        }
        s_list_sel = i;
        if (reader_open_book(i))
        {
            update_reading_ui();
        }
        else
        {
            refresh_list_ui();
        }
        return;
    }
}

void ebook_reader_open(void)
{
    ensure_screen();

    lvgl_indev_register_long_press_cb(editor_long_cb);
    lvgl_indev_register_short_press_cb(editor_center_cb);
    lvgl_indev_register_center_down_cb(NULL);
    lvgl_indev_set_lr_action_screen(s_screen, editor_left_cb, editor_right_cb);

    open_last_read_or_list();

    lv_screen_load_anim(s_screen, LV_SCREEN_LOAD_ANIM_OVER_LEFT, 150, 0, false);
}

static void leave_reader(void)
{
    if (s_view == VIEW_READ)
    {
        reader_save_progress();
    }
    reader_close_file();
    reader_free_offsets();

    lvgl_indev_register_long_press_cb(NULL);
    lvgl_indev_register_short_press_cb(NULL);
    lvgl_indev_register_center_down_cb(NULL);
    lvgl_indev_set_lr_action_screen(NULL, NULL, NULL);

    lv_obj_t *target = objects.sub_main;
    if (target != NULL)
    {
        lv_screen_load_anim(target, LV_SCREEN_LOAD_ANIM_MOVE_RIGHT, 150, 0, false);
    }
}
