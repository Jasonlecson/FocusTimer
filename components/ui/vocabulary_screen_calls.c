/**
 * @file vocabulary_screen_calls.c
 * @brief 单词背诵屏幕业务逻辑
 *
 * 实现艾宾浩斯遗忘曲线间隔复习算法：
 * - Level 0: 新词（从未学习）
 * - Level 1: 学习中（复习间隔 1 天）
 * - Level 2: 熟悉（复习间隔 3 天）
 * - Level 3: 掌握（复习间隔 7 天）
 *
 * 每次学习会话 20 个词，优先复习到期词 + 新词补充。
 */

#include "vocabulary_screen_calls.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "cet6_vocabulary.h"
#include "esp_log.h"
#include "esp_random.h"
#include "lvgl.h"
#include "lvgl_indev.h"
#include "nvs.h"
#include "nvs_storage.h"
#include "pcf85263a.h"
#include "screens.h"
#include "ui_nav.h"

static const char *TAG = "vocab";

/* ========== 常量定义 ========== */

#define VocabSessionMaxWords 20     /**< 每次学习会话最大单词数 */
#define VocabLevelMax        3      /**< 最大学习等级 */
#define VocabReviewInterval1 1      /**< Level 1 复习间隔（天） */
#define VocabReviewInterval2 3      /**< Level 2 复习间隔（天） */
#define VocabReviewInterval3 7      /**< Level 3 复习间隔（天） */

/* ========== 学习会话状态 ========== */

typedef struct
{
    uint16_t words[VocabSessionMaxWords]; /**< 本次学习的单词索引 */
    uint8_t  count;                       /**< 本次学习总数 */
    uint8_t  current;                     /**< 当前单词序号 (0-based) */
    uint16_t known_count;                 /**< 认识数量 */
    uint16_t unknown_count;               /**< 不认识数量 */
    bool     showing_meaning;             /**< 是否显示释义 */
    bool     session_active;              /**< 会话是否活跃 */
} vocab_session_t;

/* ========== 模块静态数据 ========== */

static nvs_storage_vocab_progress_t s_progress[CET6_WORD_COUNT]; /**< 学习进度数组 (~6 KB) */
static bool s_progress_loaded = false;                            /**< 进度是否已加载 */
static vocab_session_t s_session;                                 /**< 当前学习会话 */
static uint16_t s_today = 0;                                      /**< 今天的天序号（自 2000-01-01 起，0=不可用） */

#define VOCAB_BLOCK_COUNT ((CET6_WORD_COUNT + VOCAB_BLOCK_SIZE - 1) / VOCAB_BLOCK_SIZE)
static uint64_t s_dirty_block_mask = 0;                          /**< 脏块位图（bit n = 块 n 有改动） */

/* ========== 内部辅助函数 ========== */

static void vocab_mark_block_dirty(uint16_t word_index)
{
    if (word_index < CET6_WORD_COUNT)
    {
        s_dirty_block_mask |= (1ULL << (word_index / VOCAB_BLOCK_SIZE));
    }
}

static void vocab_save_dirty_progress(void)
{
    if (!s_progress_loaded || s_dirty_block_mask == 0)
    {
        return;
    }

    uint64_t pending = s_dirty_block_mask;
    uint32_t saved = 0;
    uint32_t failed = 0;
    for (uint32_t b = 0; b < VOCAB_BLOCK_COUNT; b++)
    {
        const uint64_t bit = 1ULL << b;
        if (!(pending & bit))
        {
            continue;
        }

        uint32_t start = b * VOCAB_BLOCK_SIZE;
        uint32_t count = VOCAB_BLOCK_SIZE;
        if (start + count > CET6_WORD_COUNT)
        {
            count = CET6_WORD_COUNT - start;
        }

        esp_err_t err = nvs_storage_save_vocab_block(b, &s_progress[start], count);
        if (err == ESP_OK)
        {
            s_dirty_block_mask &= ~bit; /* 仅清除成功的块，失败块留待下次重试 */
            saved++;
        }
        else
        {
            failed++;
            ESP_LOGE(TAG, "save vocab block %u failed: %s", (unsigned int)b, esp_err_to_name(err));
        }
    }

    ESP_LOGI(TAG, "progress saved (%u blocks, %u failed)", (unsigned int)saved, (unsigned int)failed);
}

/**
 * @brief 获取当前日期的天序号
 * @return 自 2000-01-01 起经过的天数；RTC 不可用或日期非法时返回 0
 *
 * 采用公历精确换算（Howard Hinnant civil-from-days 的逆变换），
 * 2099-12-31 对应 36524，可完整放入 uint16_t。
 */
static uint16_t vocab_get_current_day(void)
{
    pcf85263a_handle_t handle = pcf85263a_get_handle();
    if (handle == NULL)
    {
        return 0;
    }

    pcf85263a_datetime_t dt = {0};
    if (pcf85263a_get_datetime(handle, &dt) != ESP_OK)
    {
        return 0;
    }
    if (dt.year < 2000 || dt.year > 2099 || dt.month < 1 || dt.month > 12 || dt.day < 1 || dt.day > 31)
    {
        return 0;
    }

    int32_t y = (int32_t)dt.year - (dt.month <= 2 ? 1 : 0);
    int32_t era = (y >= 0 ? y : y - 399) / 400;
    uint32_t yoe = (uint32_t)(y - era * 400);
    int32_t mp = (int32_t)dt.month + (dt.month > 2 ? -3 : 9);
    uint32_t doy = (153U * (uint32_t)mp + 2U) / 5U + (uint32_t)dt.day - 1U;
    uint32_t doe = yoe * 365U + yoe / 4U - yoe / 100U + doy;
    int32_t days_since_1970 = era * 146097 + (int32_t)doe - 719468;

    /* 2000-01-01 距 1970-01-01 为 10957 天 */
    int32_t days_since_2000 = days_since_1970 - 10957;
    if (days_since_2000 < 0)
    {
        return 0;
    }
    return (uint16_t)days_since_2000;
}

/**
 * @brief 获取指定等级的复习间隔天数
 */
static uint8_t vocab_get_review_interval(uint8_t level)
{
    switch (level)
    {
        case 1:  return VocabReviewInterval1;
        case 2:  return VocabReviewInterval2;
        case 3:  return VocabReviewInterval3;
        default: return 0;
    }
}

/**
 * @brief 判断指定单词是否到期需要复习
 */
static bool vocab_is_due_for_review(uint32_t index)
{
    if (index >= CET6_WORD_COUNT)
    {
        return false;
    }

    uint8_t level = s_progress[index].level;
    if (level == 0 || level > VocabLevelMax)
    {
        return false;
    }
    if (s_today == 0)
    {
        /* RTC 日期不可用，无法判断间隔 */
        return false;
    }

    uint16_t last = s_progress[index].last_review_day;
    if (last == 0)
    {
        /* 旧版数据迁移后或从未记录复习日期 → 视为到期 */
        return true;
    }
    if (last > s_today)
    {
        /* 时钟被调早，避免误判为已过期很久 */
        return false;
    }

    uint8_t interval = vocab_get_review_interval(level);
    return (uint16_t)(s_today - last) >= interval;
}

/**
 * @brief 收集新词索引（level == 0）
 * @param[out] output 输出数组
 * @param max_count 最大收集数量
 * @return 实际收集数量
 */
static uint16_t vocab_collect_new_words(uint16_t *output, uint16_t max_count)
{
    uint16_t count = 0;
    for (uint32_t i = 0; i < CET6_WORD_COUNT && count < max_count; i++)
    {
        if (s_progress[i].level == 0)
        {
            output[count++] = (uint16_t)i;
        }
    }
    return count;
}

/**
 * @brief 收集到期复习词索引
 * @param[out] output 输出数组
 * @param max_count 最大收集数量
 * @return 实际收集数量
 */
static uint16_t vocab_collect_review_words(uint16_t *output, uint16_t max_count)
{
    uint16_t count = 0;
    for (uint32_t i = 0; i < CET6_WORD_COUNT && count < max_count; i++)
    {
        if (vocab_is_due_for_review(i))
        {
            output[count++] = (uint16_t)i;
        }
    }
    return count;
}

/**
 * @brief 简单的 Fisher-Yates 洗牌
 */
static void vocab_shuffle(uint16_t *array, uint16_t count)
{
    for (uint16_t i = count - 1; i > 0; i--)
    {
        uint16_t j = (uint16_t)(esp_random() % (uint32_t)(i + 1));
        uint16_t temp = array[i];
        array[i] = array[j];
        array[j] = temp;
    }
}

/**
 * @brief 构建学习会话（选词算法）
 */
static void vocab_build_session(void)
{
    memset(&s_session, 0, sizeof(s_session));

    uint16_t temp_words[VocabSessionMaxWords];
    uint16_t total = 0;

    /* 优先收集到期复习词 */
    uint16_t review_count = vocab_collect_review_words(temp_words, VocabSessionMaxWords);
    total += review_count;

    /* 补充新词 */
    if (total < VocabSessionMaxWords)
    {
        uint16_t new_count = vocab_collect_new_words(
            temp_words + total,
            VocabSessionMaxWords - total);
        total += new_count;
    }

    if (total == 0)
    {
        ESP_LOGI(TAG, "no words to study");
        s_session.session_active = false;
        return;
    }

    /* 洗牌 */
    vocab_shuffle(temp_words, total);

    /* 复制到会话 */
    s_session.count = total;
    memcpy(s_session.words, temp_words, total * sizeof(uint16_t));
    s_session.current = 0;
    s_session.known_count = 0;
    s_session.unknown_count = 0;
    s_session.showing_meaning = false;
    s_session.session_active = true;

    ESP_LOGI(TAG, "session built: %u words (%u review + %u new)",
             total, review_count, total - review_count);
}

/**
 * @brief 过滤/替换显示文本中字库不支持的字符并追加到缓冲
 *
 * - 去掉 UTF-8 零宽空格 U+200B（E2 80 8B）
 * - U+02DA ˚（E2 8B 9A）替换为 °（C2 B0），中文字库没有 U+02DA
 * - map_fullwidth_semicolon 为 true 时把全角分号 U+FF1B（EF BC 9B）换成 ASCII ';'
 *   （音标字体未收录全角字符）
 */
static void vocab_append_sanitized(char *dst, size_t dst_size, size_t *len,
                                   const char *src, bool map_fullwidth_semicolon)
{
    if (src == NULL)
    {
        return;
    }

    for (const unsigned char *p = (const unsigned char *)src; *p != '\0'; p++)
    {
        if (p[1] != '\0' && p[2] != '\0')
        {
            if (p[0] == 0xE2 && p[1] == 0x80 && p[2] == 0x8B)
            {
                p += 2;
                continue;
            }
            if (p[0] == 0xE2 && p[1] == 0x8B && p[2] == 0x9A)
            {
                p += 2;
                if (*len + 2 < dst_size)
                {
                    dst[(*len)++] = (char)0xC2;
                    dst[(*len)++] = (char)0xB0;
                }
                continue;
            }
            if (map_fullwidth_semicolon && p[0] == 0xEF && p[1] == 0xBC && p[2] == 0x9B)
            {
                p += 2;
                if (*len + 1 < dst_size)
                {
                    dst[(*len)++] = ';';
                }
                continue;
            }
        }

        if (*len + 1 < dst_size)
        {
            dst[(*len)++] = (char)*p;
        }
    }
    dst[*len] = '\0';
}

/**
 * @brief 显示当前单词到 UI
 */
static void vocab_update_ui(void)
{
    if (!s_session.session_active || s_session.current >= s_session.count)
    {
        return;
    }

    uint16_t word_index = s_session.words[s_session.current];
    const word_entry_t *word = cet6_get_word_by_index(word_index);
    if (word == NULL)
    {
        return;
    }

    /* 注意：本函数及所有调用方都在 LVGL 任务上下文（回调/输入读取）中执行，
       此时 lvgl_api_lock 已被 LVGL 任务持有；_lock_acquire 是非递归互斥量，
       再次加锁会自死锁，因此这里不能加锁。 */

    /* 更新单词 */
    if (objects.vocabulary_scr_word_label != NULL)
    {
        lv_label_set_text(objects.vocabulary_scr_word_label, word->word);
    }

    /* 更新音标 */
    if (objects.vocabulary_scr_phonetic_label != NULL)
    {
        char phonetic_buf[192];
        size_t plen = 0;
        phonetic_buf[0] = '\0';
        vocab_append_sanitized(phonetic_buf, sizeof(phonetic_buf), &plen, word->phonetic_us, true);
        vocab_append_sanitized(phonetic_buf, sizeof(phonetic_buf), &plen, " / ", true);
        vocab_append_sanitized(phonetic_buf, sizeof(phonetic_buf), &plen, word->phonetic_uk, true);
        lv_label_set_text(objects.vocabulary_scr_phonetic_label, phonetic_buf);
    }

    /* 更新释义（根据翻转状态） */
    if (objects.vocabulary_scr_meaning_label != NULL)
    {
        if (s_session.showing_meaning)
        {
            char meaning_buf[256];
            size_t mlen = 0;
            meaning_buf[0] = '\0';
            vocab_append_sanitized(meaning_buf, sizeof(meaning_buf), &mlen, word->meaning, false);
            lv_label_set_text(objects.vocabulary_scr_meaning_label, meaning_buf);
        }
        else
        {
            lv_label_set_text(objects.vocabulary_scr_meaning_label, "按中键显示释义");
        }
    }

    /* 更新例句 */
    if (objects.vocabulary_scr_example_label != NULL)
    {
        if (s_session.showing_meaning && word->example != NULL)
        {
            char example_buf[256];
            size_t elen = 0;
            example_buf[0] = '\0';
            vocab_append_sanitized(example_buf, sizeof(example_buf), &elen, word->example, false);
            lv_label_set_text(objects.vocabulary_scr_example_label, example_buf);
        }
        else
        {
            lv_label_set_text(objects.vocabulary_scr_example_label, "");
        }
    }

    /* 更新进度 */
    if (objects.vocabulary_scr_progress_label != NULL)
    {
        char progress_buf[32];
        snprintf(progress_buf, sizeof(progress_buf), "%u/%u",
                 s_session.current + 1, s_session.count);
        lv_label_set_text(objects.vocabulary_scr_progress_label, progress_buf);
    }

    /* 更新新词计数 */
    if (objects.vocabulary_scr_count_label != NULL)
    {
        char count_buf[32];
        uint16_t new_count = 0;
        for (uint32_t i = 0; i < CET6_WORD_COUNT; i++)
        {
            if (s_progress[i].level == 0)
            {
                new_count++;
            }
        }
        snprintf(count_buf, sizeof(count_buf), "新词:%u", new_count);
        lv_label_set_text(objects.vocabulary_scr_count_label, count_buf);
    }
}

/**
 * @brief 显示学习完成统计
 */
static void vocab_show_completion(void)
{
    s_session.session_active = false;

    /* 同 vocab_update_ui：调用方已在 LVGL 任务上下文中持有 lvgl_api_lock，不能再次加锁 */

    if (objects.vocabulary_scr_word_label != NULL)
    {
        lv_label_set_text(objects.vocabulary_scr_word_label, "学习完成!");
    }

    if (objects.vocabulary_scr_phonetic_label != NULL)
    {
        lv_label_set_text(objects.vocabulary_scr_phonetic_label, "");
    }

    if (objects.vocabulary_scr_meaning_label != NULL)
    {
        char buf[64];
        snprintf(buf, sizeof(buf), "认识: %u  不认识: %u",
                 s_session.known_count, s_session.unknown_count);
        lv_label_set_text(objects.vocabulary_scr_meaning_label, buf);
    }

    if (objects.vocabulary_scr_example_label != NULL)
    {
        lv_label_set_text(objects.vocabulary_scr_example_label, "");
    }

    if (objects.vocabulary_scr_progress_label != NULL)
    {
        lv_label_set_text(objects.vocabulary_scr_progress_label, "完成");
    }
}

/* ========== 长按中键返回回调 ========== */

static void vocabulary_long_press_cb(void)
{
    /* 在 encoder_read 中调用，同属 LVGL 任务上下文，锁已被持有；返回二级菜单图标页并释放背单词页 */
    ui_nav_to(SCREEN_ID_SUB_MAIN, LV_SCREEN_LOAD_ANIM_MOVE_RIGHT, 150, true);
}

/* ========== 中键短按显示/隐藏释义回调 ========== */

static void vocabulary_short_press_cb(void);

/* ========== 公共 API 实现 ========== */

esp_err_t vocabulary_init(void)
{
    memset(s_progress, 0, sizeof(s_progress));

    esp_err_t err = nvs_storage_load_vocab_progress(s_progress, CET6_WORD_COUNT);
    if (err == ESP_ERR_NVS_NOT_FOUND)
    {
        /* 首次使用，全部为新词，不需要保存 */
        ESP_LOGI(TAG, "initialized with all new words");
        s_progress_loaded = true;
        return ESP_OK;
    }
    else if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "load progress failed: %s", esp_err_to_name(err));
        return err;
    }

    s_progress_loaded = true;

    /* 统计各级别单词数 */
    uint16_t counts[4] = {0};
    for (uint32_t i = 0; i < CET6_WORD_COUNT; i++)
    {
        if (s_progress[i].level <= 3)
        {
            counts[s_progress[i].level]++;
        }
    }
    ESP_LOGI(TAG, "progress loaded: new=%u learning=%u familiar=%u mastered=%u",
             counts[0], counts[1], counts[2], counts[3]);

    return ESP_OK;
}

void vocabulary_screen_start_session(void)
{
    if (!s_progress_loaded)
    {
        vocabulary_init();
    }

    /* 注册长按中键返回回调 */
    lvgl_indev_register_long_press_cb(vocabulary_long_press_cb);

    /* 注册中键短按显示/隐藏释义回调 */
    lvgl_indev_register_short_press_cb(vocabulary_short_press_cb);

    /* 注册左右键直接动作：左键=不认识，右键=认识 */
    lvgl_indev_set_lr_action_screen(objects.vocabulary,
                                    vocabulary_answer_unknown,
                                    vocabulary_answer_known);

    /* 更新今天的天序号，用于复习间隔判断 */
    s_today = vocab_get_current_day();

    /* 构建学习会话 */
    vocab_build_session();

    if (s_session.session_active)
    {
        vocab_update_ui();
    }
    else
    {
        vocab_show_completion();
    }
}

void vocabulary_screen_stop_session(void)
{
    /* 注销长按中键返回回调 */
    lvgl_indev_register_long_press_cb(NULL);

    /* 注销中键短按回调 */
    lvgl_indev_register_short_press_cb(NULL);

    /* 注销左右键直接动作 */
    lvgl_indev_set_lr_action_screen(NULL, NULL, NULL);

    if (s_progress_loaded)
    {
        vocab_save_dirty_progress();
    }

    s_session.session_active = false;
}

void vocabulary_answer_known(void)
{
    if (!s_session.session_active || s_session.current >= s_session.count)
    {
        return;
    }

    uint16_t word_index = s_session.words[s_session.current];

    /* 等级 +1（不超过最大值） */
    if (s_progress[word_index].level < VocabLevelMax)
    {
        s_progress[word_index].level++;
    }
    s_progress[word_index].last_review_day = s_today;
    vocab_mark_block_dirty(word_index);
    s_session.known_count++;

    /* 下一词 */
    s_session.current++;
    s_session.showing_meaning = false;

    if (s_session.current >= s_session.count)
    {
        /* 保存进度并显示完成 */
        vocab_save_dirty_progress();
        vocab_show_completion();
    }
    else
    {
        vocab_update_ui();
    }
}

void vocabulary_answer_unknown(void)
{
    if (!s_session.session_active || s_session.current >= s_session.count)
    {
        return;
    }

    uint16_t word_index = s_session.words[s_session.current];

    /* 等级重置为 1（学习中） */
    s_progress[word_index].level = 1;
    s_progress[word_index].last_review_day = s_today;
    vocab_mark_block_dirty(word_index);
    s_session.unknown_count++;

    /* 下一词 */
    s_session.current++;
    s_session.showing_meaning = false;

    if (s_session.current >= s_session.count)
    {
        /* 保存进度并显示完成 */
        vocab_save_dirty_progress();
        vocab_show_completion();
    }
    else
    {
        vocab_update_ui();
    }
}

void vocabulary_toggle_meaning(void)
{
    s_session.showing_meaning = !s_session.showing_meaning;
    vocab_update_ui();
}

static void vocabulary_short_press_cb(void)
{
    vocabulary_toggle_meaning();
}
