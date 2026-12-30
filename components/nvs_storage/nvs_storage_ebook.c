#include "nvs_storage.h"

#include <string.h>

#include "nvs.h"

/* ========== 电子书阅读进度存储 ========== */

#define EbookNvsNamespace "ebook"
#define EbookProgressKey "progress"

esp_err_t nvs_storage_load_ebook_progress(nvs_storage_ebook_progress_t *progress)
{
    if (progress == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }
    memset(progress, 0, sizeof(*progress));

    nvs_handle_t handle;
    esp_err_t err = nvs_open(EbookNvsNamespace, NVS_READONLY, &handle);
    if (err != ESP_OK)
    {
        return err;
    }

    size_t required = sizeof(*progress);
    err = nvs_get_blob(handle, EbookProgressKey, progress, &required);
    nvs_close(handle);

    if (err == ESP_OK && required != sizeof(*progress))
    {
        return ESP_ERR_INVALID_SIZE;
    }
    if (err == ESP_OK)
    {
        progress->book[NVS_STORAGE_EBOOK_NAME_LEN - 1] = '\0';
    }
    return err;
}

esp_err_t nvs_storage_save_ebook_progress(const nvs_storage_ebook_progress_t *progress)
{
    if (progress == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    nvs_handle_t handle;
    esp_err_t err = nvs_open(EbookNvsNamespace, NVS_READWRITE, &handle);
    if (err != ESP_OK)
    {
        return err;
    }

    err = nvs_set_blob(handle, EbookProgressKey, progress, sizeof(*progress));
    if (err == ESP_OK)
    {
        err = nvs_commit(handle);
    }
    nvs_close(handle);
    return err;
}
