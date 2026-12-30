#include "nvs_storage.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "nvs.h"

static const char *TAG = "nvs_storage";

/* ========== 词汇学习进度存储（分块增量） ========== */

#define VocabNvsNamespace "vocab"
#define VocabBlockKeyPrefix "vblk"
#define VocabBlockKeyLen 8

static void vocab_block_key(uint32_t block_index, char *buf, size_t buf_size)
{
    /* 当前词库 2078 词仅 33 块，键名固定两位足够；取模同时消除 -O2 下的格式截断告警 */
    snprintf(buf, buf_size, "%s%02u", VocabBlockKeyPrefix, (unsigned int)(block_index % 100U));
}

static uint32_t vocab_block_count(uint32_t word_count)
{
    return (word_count + VOCAB_BLOCK_SIZE - 1) / VOCAB_BLOCK_SIZE;
}

esp_err_t nvs_storage_load_vocab_progress(nvs_storage_vocab_progress_t *progress, uint32_t word_count)
{
    if (progress == NULL || word_count == 0)
    {
        return ESP_ERR_INVALID_ARG;
    }

    nvs_handle_t handle;
    esp_err_t err = nvs_open(VocabNvsNamespace, NVS_READONLY, &handle);
    if (err != ESP_OK)
    {
        return err;
    }

    uint32_t blocks = vocab_block_count(word_count);
    bool any_loaded = false;
    bool migrated = false;

    for (uint32_t b = 0; b < blocks; b++)
    {
        uint32_t start = b * VOCAB_BLOCK_SIZE;
        uint32_t count = VOCAB_BLOCK_SIZE;
        if (start + count > word_count)
        {
            count = word_count - start;
        }

        char key[VocabBlockKeyLen];
        vocab_block_key(b, key, sizeof(key));

        const size_t expected = count * sizeof(nvs_storage_vocab_progress_t);
        size_t required = expected;
        esp_err_t blk_err = nvs_get_blob(handle, key, &progress[start], &required);
        if (blk_err == ESP_OK)
        {
            if (required == expected)
            {
                /* 当前格式，直接使用 */
            }
            else if (required == count * VOCAB_LEGACY_ENTRY_SIZE)
            {
                /* 旧版 2 字节格式 {level, review_day}：原地倒序转换为新格式（3 字节/词）
                   旧 review_day 从未累加，迁移后 last_review_day=0（下次进入视为到期） */
                uint8_t *base = (uint8_t *)&progress[start];
                for (uint32_t i = count; i-- > 0;)
                {
                    uint8_t legacy_level = base[i * VOCAB_LEGACY_ENTRY_SIZE];
                    uint8_t *dst = base + i * sizeof(nvs_storage_vocab_progress_t);
                    dst[0] = legacy_level;
                    dst[1] = 0;
                    dst[2] = 0;
                }
                migrated = true;
            }
            else
            {
                ESP_LOGE(TAG, "vocab block %u unexpected size %u (expected %u)",
                         (unsigned int)b, (unsigned int)required, (unsigned int)expected);
                err = ESP_ERR_INVALID_SIZE;
                break;
            }
            any_loaded = true;
        }
        else if (blk_err == ESP_ERR_NVS_NOT_FOUND)
        {
            memset(&progress[start], 0, expected);
        }
        else
        {
            ESP_LOGE(TAG, "load vocab block %u failed: %s", (unsigned int)b, esp_err_to_name(blk_err));
            err = blk_err;
            break;
        }
    }

    nvs_close(handle);

    if (migrated)
    {
        ESP_LOGI(TAG, "vocab progress migrated from legacy 2-byte format");
    }

    if (!any_loaded && err == ESP_OK)
    {
        ESP_LOGI(TAG, "no vocab progress found, first use");
        return ESP_ERR_NVS_NOT_FOUND;
    }

    return err;
}

esp_err_t nvs_storage_save_vocab_block(uint32_t block_index,
                                        const nvs_storage_vocab_progress_t *block_data,
                                        uint32_t block_word_count)
{
    if (block_data == NULL || block_word_count == 0 || block_word_count > VOCAB_BLOCK_SIZE)
    {
        return ESP_ERR_INVALID_ARG;
    }

    nvs_handle_t handle;
    esp_err_t err = nvs_open(VocabNvsNamespace, NVS_READWRITE, &handle);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "open vocab nvs failed: %s", esp_err_to_name(err));
        return err;
    }

    char key[VocabBlockKeyLen];
    vocab_block_key(block_index, key, sizeof(key));

    size_t blob_size = block_word_count * sizeof(nvs_storage_vocab_progress_t);
    err = nvs_set_blob(handle, key, block_data, blob_size);
    if (err == ESP_OK)
    {
        err = nvs_commit(handle);
    }
    nvs_close(handle);

    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "save vocab block %u failed: %s", (unsigned int)block_index, esp_err_to_name(err));
    }

    return err;
}

esp_err_t nvs_storage_save_vocab_progress(const nvs_storage_vocab_progress_t *progress, uint32_t word_count)
{
    if (progress == NULL || word_count == 0)
    {
        return ESP_ERR_INVALID_ARG;
    }

    uint32_t blocks = vocab_block_count(word_count);
    esp_err_t err = ESP_OK;

    for (uint32_t b = 0; b < blocks; b++)
    {
        uint32_t start = b * VOCAB_BLOCK_SIZE;
        uint32_t count = VOCAB_BLOCK_SIZE;
        if (start + count > word_count)
        {
            count = word_count - start;
        }

        esp_err_t blk_err = nvs_storage_save_vocab_block(b, &progress[start], count);
        if (blk_err != ESP_OK)
        {
            err = blk_err;
        }
    }

    return err;
}
