#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/lock.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "st7305_2p9.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_io.h"
#include "lvgl.h"
#include "spi_shared_lock.h"

#define TAG "lvgl_user"
#define LVGL_TICK_PERIOD_MS 10
#define LVGL_PALETTE_SIZE 8

// LVGL library is not thread-safe, this example will call LVGL APIs from different tasks, so use a mutex to protect it
_lock_t lvgl_api_lock;
lv_display_t *lvgl_display = NULL;
static uint8_t panel_buffer[LCD_H_RES * LCD_V_RES / 8];
static uint8_t *s_lcd_dma_buf = NULL;
static SemaphoreHandle_t s_lcd_flush_done_sem = NULL;
static volatile lv_disp_rotation_t display_rotation = LV_DISPLAY_ROTATION_90;
static TaskHandle_t s_lvgl_task = NULL;
static bool s_flush_union_valid = false;
static int s_flush_x1 = 0;
static int s_flush_y1 = 0;
static int s_flush_x2 = 0;
static int s_flush_y2 = 0;

#define LVGL_TASK_PRIO_NORMAL 2
#define LVGL_TASK_PRIO_GAME 6

#define LCD_PANEL_ROW_BYTES (LCD_H_RES / 4)
#define LCD_X_ALIGN 12
#define LCD_Y_ALIGN 2

static int lcd_align_down(int value, int align)
{
    return (value / align) * align;
}

static int lcd_align_up(int value, int align)
{
    return ((value + align - 1) / align) * align;
}

static void lcd_map_logical_area(const lv_area_t *area,
                                 int *phys_x1, int *phys_y1,
                                 int *phys_x2, int *phys_y2)
{
    switch (display_rotation)
    {
        case LV_DISPLAY_ROTATION_90:
            *phys_x1 = LCD_H_RES - 1 - area->y2;
            *phys_x2 = LCD_H_RES - 1 - area->y1;
            *phys_y1 = area->x1;
            *phys_y2 = area->x2;
            break;
        case LV_DISPLAY_ROTATION_270:
            *phys_x1 = area->y1;
            *phys_x2 = area->y2;
            *phys_y1 = LCD_V_RES - 1 - area->x2;
            *phys_y2 = LCD_V_RES - 1 - area->x1;
            break;
        case LV_DISPLAY_ROTATION_180:
            *phys_x1 = LCD_H_RES - 1 - area->x2;
            *phys_x2 = LCD_H_RES - 1 - area->x1;
            *phys_y1 = LCD_V_RES - 1 - area->y2;
            *phys_y2 = LCD_V_RES - 1 - area->y1;
            break;
        case LV_DISPLAY_ROTATION_0:
        default:
            *phys_x1 = area->x1;
            *phys_x2 = area->x2;
            *phys_y1 = area->y1;
            *phys_y2 = area->y2;
            break;
    }
}

static void lcd_copy_window(int x_start, int y_start, int x_end, int y_end, uint8_t *dst)
{
    const int win_row_bytes = (x_end - x_start) / 4;
    int dst_row = 0;

    for (int y = y_start; y < y_end; y += 2)
    {
        const uint8_t *src = &panel_buffer[(y / 2) * LCD_PANEL_ROW_BYTES + (x_start / 4)];
        memcpy(dst + dst_row * win_row_bytes, src, (size_t)win_row_bytes);
        dst_row++;
    }
}

static void lcd_pack_area_90(const lv_area_t *area, int log_width, int log_height,
                             uint32_t stride, const uint8_t *bitmap)
{
    const int panel_row_bytes = LCD_H_RES / 4;
    for (int log_y = 0; log_y < log_height; log_y++)
    {
        const int phys_x = LCD_H_RES - 1 - (area->y1 + log_y);
        const int real_x = phys_x >> 2;
        const uint8_t bit_hi = (uint8_t)(1u << (7 - ((phys_x & 3) * 2)));
        const uint8_t bit_lo = (uint8_t)(bit_hi >> 1);
        const uint8_t *src_row = bitmap + log_y * stride;
        int x = area->x1;
        int lx = 0;

        if (x & 1)
        {
            uint8_t *dst = &panel_buffer[(x >> 1) * panel_row_bytes + real_x];
            uint8_t bit = (src_row[0] & 0x80u) ? bit_lo : 0;
            *dst = (uint8_t)((*dst & ~bit_lo) | bit);
            x++;
            lx++;
        }
        for (; lx + 1 < log_width; lx += 2, x += 2)
        {
            uint8_t *dst = &panel_buffer[(x >> 1) * panel_row_bytes + real_x];
            uint8_t hi = (src_row[lx >> 3] & (uint8_t)(0x80u >> (lx & 7))) ? bit_hi : 0;
            int lx1 = lx + 1;
            uint8_t lo = (src_row[lx1 >> 3] & (uint8_t)(0x80u >> (lx1 & 7))) ? bit_lo : 0;
            *dst = (uint8_t)((*dst & ~(uint8_t)(bit_hi | bit_lo)) | hi | lo);
        }
        if (lx < log_width)
        {
            uint8_t *dst = &panel_buffer[(x >> 1) * panel_row_bytes + real_x];
            uint8_t bit = (src_row[lx >> 3] & (uint8_t)(0x80u >> (lx & 7))) ? bit_hi : 0;
            *dst = (uint8_t)((*dst & ~bit_hi) | bit);
        }
    }
}

static void lcd_pack_area_270(const lv_area_t *area, int log_width, int log_height,
                              uint32_t stride, const uint8_t *bitmap)
{
    const int panel_row_bytes = LCD_H_RES / 4;
    for (int log_y = 0; log_y < log_height; log_y++)
    {
        const int phys_x = area->y1 + log_y;
        const int real_x = phys_x >> 2;
        const uint8_t bit_hi = (uint8_t)(1u << (7 - ((phys_x & 3) * 2)));
        const uint8_t bit_lo = (uint8_t)(bit_hi >> 1);
        const uint8_t *src_row = bitmap + log_y * stride;
        int phys_y = LCD_V_RES - 1 - area->x1;
        int lx = 0;

        if (phys_y & 1)
        {
            uint8_t *dst = &panel_buffer[(phys_y >> 1) * panel_row_bytes + real_x];
            uint8_t bit = (src_row[0] & 0x80u) ? bit_lo : 0;
            *dst = (uint8_t)((*dst & ~bit_lo) | bit);
            phys_y--;
            lx++;
        }
        for (; lx + 1 < log_width; lx += 2, phys_y -= 2)
        {
            uint8_t *dst = &panel_buffer[(phys_y >> 1) * panel_row_bytes + real_x];
            uint8_t hi = (src_row[lx >> 3] & (uint8_t)(0x80u >> (lx & 7))) ? bit_hi : 0;
            int lx1 = lx + 1;
            uint8_t lo = (src_row[lx1 >> 3] & (uint8_t)(0x80u >> (lx1 & 7))) ? bit_lo : 0;
            *dst = (uint8_t)((*dst & ~(uint8_t)(bit_hi | bit_lo)) | hi | lo);
        }
        if (lx < log_width)
        {
            uint8_t *dst = &panel_buffer[(phys_y >> 1) * panel_row_bytes + real_x];
            uint8_t bit = (src_row[lx >> 3] & (uint8_t)(0x80u >> (lx & 7))) ? bit_hi : 0;
            *dst = (uint8_t)((*dst & ~bit_hi) | bit);
        }
    }
}

static void lcd_union_flush_area(int phys_x1, int phys_y1, int phys_x2, int phys_y2)
{
    if (!s_flush_union_valid)
    {
        s_flush_x1 = phys_x1;
        s_flush_y1 = phys_y1;
        s_flush_x2 = phys_x2;
        s_flush_y2 = phys_y2;
        s_flush_union_valid = true;
        return;
    }

    if (phys_x1 < s_flush_x1)
    {
        s_flush_x1 = phys_x1;
    }
    if (phys_y1 < s_flush_y1)
    {
        s_flush_y1 = phys_y1;
    }
    if (phys_x2 > s_flush_x2)
    {
        s_flush_x2 = phys_x2;
    }
    if (phys_y2 > s_flush_y2)
    {
        s_flush_y2 = phys_y2;
    }
}

static void lcd_wait_flush_done(void)
{
    if (s_lcd_flush_done_sem == NULL)
    {
        return;
    }
    if (xSemaphoreTake(s_lcd_flush_done_sem, pdMS_TO_TICKS(200)) != pdTRUE)
    {
        ESP_LOGW(TAG, "LCD flush timeout");
    }
}

lv_disp_rotation_t lvgl_user_get_rotation(void)
{
    return display_rotation;
}

void lvgl_user_set_rotation(lv_disp_rotation_t rotation)
{
    if (lvgl_display == NULL)
    {
        display_rotation = rotation;
        return;
    }

    _lock_acquire(&lvgl_api_lock);

    if (display_rotation != rotation)
    {
        display_rotation = rotation;

        // Force a full redraw immediately so new rotation mapping is flushed at once.
        lv_obj_invalidate(lv_screen_active());
        lv_refr_now(lvgl_display);
    }

    _lock_release(&lvgl_api_lock);
}

void lvgl_user_set_game_mode(bool enable)
{
    if (s_lvgl_task == NULL)
    {
        return;
    }
    vTaskPrioritySet(s_lvgl_task, enable ? LVGL_TASK_PRIO_GAME : LVGL_TASK_PRIO_NORMAL);
}

static bool notify_lvgl_flush_ready(esp_lcd_panel_io_handle_t io_panel, esp_lcd_panel_io_event_data_t *edata, void *user_ctx)
{
    BaseType_t high_task_wakeup = pdFALSE;
    if (s_lcd_flush_done_sem != NULL)
    {
        xSemaphoreGiveFromISR(s_lcd_flush_done_sem, &high_task_wakeup);
    }
    return high_task_wakeup == pdTRUE;
}

static void lvgl_flush_cb_partial(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    esp_lcd_panel_handle_t panel_handle = (esp_lcd_panel_handle_t)lv_display_get_user_data(disp);
    int log_width = area->x2 - area->x1 + 1;
    int log_height = area->y2 - area->y1 + 1;
    lv_draw_buf_t *draw_buf = lv_display_get_buf_active(disp);
    uint32_t stride = (draw_buf) ? draw_buf->header.stride : ((log_width + 7) / 8);
    uint8_t *bitmap = px_map + LVGL_PALETTE_SIZE;
    const bool area_in_bounds = (area->x1 >= 0 && area->x2 < LCD_V_RES &&
                                 area->y1 >= 0 && area->y2 < LCD_H_RES);

    if (display_rotation == LV_DISPLAY_ROTATION_90 && area_in_bounds)
    {
        lcd_pack_area_90(area, log_width, log_height, stride, bitmap);
    }
    else if (display_rotation == LV_DISPLAY_ROTATION_270 && area_in_bounds)
    {
        lcd_pack_area_270(area, log_width, log_height, stride, bitmap);
    }
    else
    {
        for (int log_y = 0; log_y < log_height; log_y++)
        {
            for (int log_x = 0; log_x < log_width; log_x++)
            {
                bool is_set = bitmap[log_y * stride + (log_x / 8)] & (1 << (7 - (log_x % 8)));

                int point_phys_x = area->x1 + log_x;
                int point_phys_y = area->y1 + log_y;

                if (display_rotation == LV_DISPLAY_ROTATION_90)
                {
                    point_phys_x = LCD_H_RES - 1 - (area->y1 + log_y);
                    point_phys_y = area->x1 + log_x;
                }
                else if (display_rotation == LV_DISPLAY_ROTATION_180)
                {
                    point_phys_x = LCD_H_RES - 1 - (area->x1 + log_x);
                    point_phys_y = LCD_V_RES - 1 - (area->y1 + log_y);
                }
                else if (display_rotation == LV_DISPLAY_ROTATION_270)
                {
                    point_phys_x = area->y1 + log_y;
                    point_phys_y = LCD_V_RES - 1 - (area->x1 + log_x);
                }

                if (point_phys_x >= 0 && point_phys_x < LCD_H_RES && point_phys_y >= 0 && point_phys_y < LCD_V_RES)
                {
                    uint real_x = point_phys_x / 4;
                    uint real_y = point_phys_y / 2;
                    uint write_byte_index = real_y * (LCD_H_RES / 4) + real_x;
                    uint one_two = (point_phys_y % 2 == 0) ? 0 : 1;
                    uint line_bit_4 = point_phys_x % 4;
                    uint8_t write_bit = 7 - (line_bit_4 * 2 + one_two);

                    if (is_set)
                    {
                        panel_buffer[write_byte_index] |= (1 << write_bit);
                    }
                    else
                    {
                        panel_buffer[write_byte_index] &= ~(1 << write_bit);
                    }
                }
            }
        }
    }

    int phys_x1 = 0;
    int phys_y1 = 0;
    int phys_x2 = LCD_H_RES - 1;
    int phys_y2 = LCD_V_RES - 1;
    lcd_map_logical_area(area, &phys_x1, &phys_y1, &phys_x2, &phys_y2);

    if (phys_x1 < 0)
    {
        phys_x1 = 0;
    }
    if (phys_y1 < 0)
    {
        phys_y1 = 0;
    }
    if (phys_x2 >= LCD_H_RES)
    {
        phys_x2 = LCD_H_RES - 1;
    }
    if (phys_y2 >= LCD_V_RES)
    {
        phys_y2 = LCD_V_RES - 1;
    }

    lcd_union_flush_area(phys_x1, phys_y1, phys_x2, phys_y2);

    if (!lv_display_flush_is_last(disp))
    {
        lv_display_flush_ready(disp);
        return;
    }

    int x_start = lcd_align_down(s_flush_x1, LCD_X_ALIGN);
    int y_start = lcd_align_down(s_flush_y1, LCD_Y_ALIGN);
    int x_end = lcd_align_up(s_flush_x2 + 1, LCD_X_ALIGN);
    int y_end = lcd_align_up(s_flush_y2 + 1, LCD_Y_ALIGN);
    s_flush_union_valid = false;
    if (x_end > LCD_H_RES)
    {
        x_end = LCD_H_RES;
    }
    if (y_end > LCD_V_RES)
    {
        y_end = LCD_V_RES;
    }

    const bool full_frame = (x_start == 0 && y_start == 0 && x_end == LCD_H_RES && y_end == LCD_V_RES);
    const uint8_t *tx_buf = panel_buffer;
    if (!full_frame && s_lcd_dma_buf != NULL)
    {
        lcd_copy_window(x_start, y_start, x_end, y_end, s_lcd_dma_buf);
        tx_buf = s_lcd_dma_buf;
    }
    else
    {
        x_start = 0;
        y_start = 0;
        x_end = LCD_H_RES;
        y_end = LCD_V_RES;
        tx_buf = panel_buffer;
    }

    if (!spi_shared_lock_take(portMAX_DELAY))
    {
        ESP_LOGE(TAG, "Failed to take shared SPI lock");
        lv_display_flush_ready(disp);
        return;
    }

    if (s_lcd_flush_done_sem != NULL)
    {
        (void)xSemaphoreTake(s_lcd_flush_done_sem, 0);
    }

    esp_lcd_panel_draw_bitmap(panel_handle, x_start, y_start, x_end, y_end, tx_buf);
    lcd_wait_flush_done();
    spi_shared_lock_give();
    lv_display_flush_ready(disp);
}

static void increase_lvgl_tick(void *arg)
{
    /* Tell LVGL how many milliseconds has elapsed */
    lv_tick_inc(LVGL_TICK_PERIOD_MS);
}

static void lvgl_port_task(void *arg)
{
    ESP_LOGI(TAG, "Starting LVGL task");
    uint32_t time_till_next_ms = 0;
    while (1)
    {
        _lock_acquire(&lvgl_api_lock);
        time_till_next_ms = lv_timer_handler();
        _lock_release(&lvgl_api_lock);
        // in case of triggering a task watch dog time out
        time_till_next_ms = MAX(time_till_next_ms, 1);
        // in case of lvgl display not ready yet
        time_till_next_ms = MIN(time_till_next_ms, 500);
        vTaskDelay(pdMS_TO_TICKS(time_till_next_ms));
    }
}

static void lvgl_user_init_common(esp_lcd_panel_handle_t panel_handle,
                                  esp_lcd_panel_io_handle_t io_handle,
                                  bool oneshot)
{
    // 初始化 panel_buffer 为白色，避免启动时显示黑屏
    memset(panel_buffer, 0xFF, sizeof(panel_buffer));
    if (s_lcd_dma_buf == NULL)
    {
        s_lcd_dma_buf = heap_caps_malloc(sizeof(panel_buffer), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
        if (s_lcd_dma_buf == NULL)
        {
            ESP_LOGW(TAG, "LCD DMA window buffer alloc failed, fallback to full-frame flush");
        }
    }

    if (s_lcd_flush_done_sem == NULL)
    {
        s_lcd_flush_done_sem = xSemaphoreCreateBinary();
        assert(s_lcd_flush_done_sem);
    }
    /* 先注册 DMA 完成回调，确保后续清屏 DMA 也能等到完成再释放缓冲区 */
    ESP_LOGI(TAG, "Register io panel event callback for LVGL flush ready notification");
    const esp_lcd_panel_io_callbacks_t cbs = {
        .on_color_trans_done = notify_lvgl_flush_ready,
    };
    esp_lcd_panel_io_register_event_callbacks(io_handle, &cbs, NULL);

    if (!oneshot)
    {
        // 屏幕分辨率为 168x384。
        // 按前面的换算规则: 宽度168需要 (168/12)*3 = 42 Byte ；高度 384/2 = 192 个双行。
        size_t full_sz = 42 * 192;                                      // 8064 Bytes
        uint8_t *clear_buf = heap_caps_malloc(full_sz, MALLOC_CAP_DMA); // 最好放置在DMA可用内存中避免SPI报错
        if (clear_buf)
        {
            memset(clear_buf, 0xFF, full_sz); // 0xFF(白色)，避免黑屏闪烁
            esp_lcd_panel_draw_bitmap(panel_handle, 0, 0, 168, 384, clear_buf);
            /* tx_color 是异步 DMA，必须等传输完成后再释放缓冲区，否则 DMA 可能踩到已释放内存 */
            if (xSemaphoreTake(s_lcd_flush_done_sem, pdMS_TO_TICKS(300)) != pdTRUE)
            {
                ESP_LOGW(TAG, "clear screen DMA timeout");
            }
            free(clear_buf);
        }
    }

    if (oneshot)
    {
        ESP_LOGI(TAG, "Initialize LVGL oneshot");
    }
    else
    {
        ESP_LOGI(TAG, "Initialize LVGL");
    }
    lv_init();

    // create a lvgl display
    lvgl_display = lv_display_create(LCD_H_RES, LCD_V_RES);
    // associate the i2c panel handle to the display
    lv_display_set_user_data(lvgl_display, panel_handle);
    // create draw buffer
    void *buf = NULL;
    ESP_LOGI(TAG, "Allocate separate LVGL draw buffers");
    // LVGL reserves 2 x 4 bytes in the buffer, as these are assumed to be used as a palette.
    size_t draw_buffer_sz = LCD_H_RES * LCD_V_RES / 8 + LVGL_PALETTE_SIZE;
    buf = heap_caps_calloc(1, draw_buffer_sz, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    assert(buf);

    // LVGL9 suooprt new monochromatic format.
    lv_display_set_color_format(lvgl_display, LV_COLOR_FORMAT_I1);

    // 测试来看，局部刷新在低CPU频率下的性能提升显著
    // initialize LVGL draw buffers
    lv_display_set_buffers(lvgl_display, buf, NULL, draw_buffer_sz, LV_DISPLAY_RENDER_MODE_PARTIAL);
    // set the callback which can copy the rendered image to an area of the display
    lv_display_set_flush_cb(lvgl_display, lvgl_flush_cb_partial);

    ESP_LOGI(TAG, "Apply Mono theme");
    // 对单色屏（黑底白字还是白底黑字可以按需设置 false 或 true）
    lv_theme_t *th = lv_theme_mono_init(lvgl_display, false, LV_FONT_DEFAULT);
    lv_display_set_theme(lvgl_display, th);

    /* 在启动 LVGL 任务之前先设置好横屏方向，避免 LVGL 任务先跑起来用竖屏默认参数渲染 */
    _lock_acquire(&lvgl_api_lock);
    lv_display_set_rotation(lvgl_display, LV_DISPLAY_ROTATION_90);
    _lock_release(&lvgl_api_lock);

    if (!oneshot)
    {
        ESP_LOGI(TAG, "Use esp_timer as LVGL tick timer");
        const esp_timer_create_args_t lvgl_tick_timer_args = {
            .callback = &increase_lvgl_tick,
            .name = "lvgl_tick"};
        esp_timer_handle_t lvgl_tick_timer = NULL;
        ESP_ERROR_CHECK(esp_timer_create(&lvgl_tick_timer_args, &lvgl_tick_timer));
        ESP_ERROR_CHECK(esp_timer_start_periodic(lvgl_tick_timer, LVGL_TICK_PERIOD_MS * 1000));

        ESP_LOGI(TAG, "Create LVGL task");
        if (xTaskCreate(lvgl_port_task, "LVGL", 8 * 1024, NULL, LVGL_TASK_PRIO_NORMAL, &s_lvgl_task) != pdPASS)
        {
            ESP_LOGE(TAG, "Failed to create LVGL task");
            s_lvgl_task = NULL;
        }
    }
}

void lvgl_user_init(esp_lcd_panel_handle_t panel_handle, esp_lcd_panel_io_handle_t io_handle)
{
    lvgl_user_init_common(panel_handle, io_handle, false);
}

void lvgl_user_init_oneshot(esp_lcd_panel_handle_t panel_handle, esp_lcd_panel_io_handle_t io_handle)
{
    lvgl_user_init_common(panel_handle, io_handle, true);
}
