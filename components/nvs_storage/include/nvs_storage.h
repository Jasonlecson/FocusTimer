#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    uint16_t focus_minutes;
    uint16_t rest_minutes;
    uint8_t focus_count;
    uint8_t nap_count;
} nvs_storage_daily_totals_t;

esp_err_t nvs_storage_init(void);
esp_err_t nvs_storage_save_daily_record(void);
esp_err_t nvs_storage_sync_current_day(void);
esp_err_t nvs_storage_is_midnight(bool *is_midnight);
esp_err_t nvs_storage_get_records_json(char *buffer, size_t buffer_size, size_t *out_length);

esp_err_t nvs_storage_accumulate_focus_minutes(uint16_t minutes);
esp_err_t nvs_storage_accumulate_rest_minutes(uint16_t minutes);
esp_err_t nvs_storage_increment_focus_count(void);
esp_err_t nvs_storage_increment_nap_count(void);
esp_err_t nvs_storage_reset_daily_counters(void);
esp_err_t nvs_storage_get_daily_totals(nvs_storage_daily_totals_t *totals);
esp_err_t nvs_storage_get_tracked_date(char *date_buffer, size_t buffer_size);
esp_err_t nvs_storage_set_daily_counts(uint8_t focus_count, uint8_t nap_count);
esp_err_t nvs_storage_set_daily_minutes(uint16_t focus_minutes, uint16_t rest_minutes);

/** Default pomodoro stage durations (minutes) */
#define NVS_STORAGE_DEFAULT_FOCUS_MIN 25
#define NVS_STORAGE_DEFAULT_REST_MIN 5

/**
 * @brief Pomodoro timer duration settings (NVS-backed, single source of truth)
 */
typedef struct
{
    uint8_t focus_min;
    uint8_t rest_min;
} nvs_storage_pomodoro_duration_t;

/**
 * @brief Load focus/rest duration from NVS (0 or missing → defaults)
 */
esp_err_t nvs_storage_get_pomodoro_duration(nvs_storage_pomodoro_duration_t *out);

/**
 * @brief Persist focus/rest duration to NVS
 */
esp_err_t nvs_storage_set_pomodoro_duration(const nvs_storage_pomodoro_duration_t *duration);

/**
 * @brief 词汇学习进度结构体（紧凑二进制格式）
 * @note 每个词 3 字节，2078 词共 ~6.1 KB。
 *       兼容旧版 2 字节格式（{level, review_day}）：加载时自动迁移，
 *       旧格式的 review_day 从未累加，迁移后 last_review_day 记为 0（视为从未记录）。
 */
typedef struct __attribute__((packed))
{
    uint8_t level;             /**< 学习等级 (0=新词, 1=学习中, 2=熟悉, 3=掌握) */
    uint16_t last_review_day;  /**< 上次复习日期（自 2000-01-01 起的天数，0=从未复习） */
} nvs_storage_vocab_progress_t;

/** 旧版进度条目大小（2 字节，仅用于加载时兼容迁移） */
#define VOCAB_LEGACY_ENTRY_SIZE 2U

/**
 * @brief 词汇进度分块存储参数
 * @note 每块 64 词 = 192 字节（旧版 2 字节/词时为 128 字节），
 *       降低 NVS 单次写入量（整体重写 6KB → 改动块 192B）
 */
#define VOCAB_BLOCK_SIZE 64

/**
 * @brief 加载词汇学习进度
 * @param progress 输出缓冲区，大小至少为 word_count 个 nvs_storage_vocab_progress_t
 * @param word_count 词库单词总数
 * @return ESP_OK 成功，ESP_ERR_NVS_NOT_FOUND 无存储数据（首次使用）
 */
esp_err_t nvs_storage_load_vocab_progress(nvs_storage_vocab_progress_t *progress, uint32_t word_count);

/**
 * @brief 保存词汇学习进度
 * @param progress 进度数据数组
 * @param word_count 词库单词总数
 * @return ESP_OK 成功
 */
esp_err_t nvs_storage_save_vocab_progress(const nvs_storage_vocab_progress_t *progress, uint32_t word_count);

/**
 * @brief 保存单块词汇进度（增量写入）
 * @param block_index 块索引（0 起）
 * @param block_data 该块的数据指针
 * @param block_word_count 该块词条数（最后一块可能不满 64）
 * @return ESP_OK 成功
 */
esp_err_t nvs_storage_save_vocab_block(uint32_t block_index,
                                       const nvs_storage_vocab_progress_t *block_data,
                                       uint32_t block_word_count);

/**
 * @brief 电子书阅读进度（记住上次打开的书与页码）
 */
#define NVS_STORAGE_EBOOK_NAME_LEN 64

typedef struct __attribute__((packed))
{
    char book[NVS_STORAGE_EBOOK_NAME_LEN]; /**< 上次阅读的文件名（含扩展名） */
    uint32_t page;                          /**< 上次阅读的页码（0 起） */
} nvs_storage_ebook_progress_t;

/**
 * @brief 加载电子书阅读进度
 * @return ESP_OK 成功，ESP_ERR_NVS_NOT_FOUND 无记录
 */
esp_err_t nvs_storage_load_ebook_progress(nvs_storage_ebook_progress_t *progress);

/**
 * @brief 保存电子书阅读进度
 */
esp_err_t nvs_storage_save_ebook_progress(const nvs_storage_ebook_progress_t *progress);

#ifdef __cplusplus
}
#endif