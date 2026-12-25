#include "app_nvs.h"

static nvs_handle_t g_nvs_handle = 0;          // 全局唯一NVS句柄实例
static bool s_nvs_inited = false;

bool app_nvs_init(void)
{
    if (s_nvs_inited)
    {
        return true;
    }

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        // NVS partition was truncated and needs to be erased
        // Retry nvs_flash_init
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    s_nvs_inited = (err == ESP_OK);
    return s_nvs_inited;
}


esp_err_t app_nvs_set_blob(const char *key, const void *data, size_t data_size)
{
    
    esp_err_t err = ESP_OK;
    err = nvs_open("storage", NVS_READWRITE, &g_nvs_handle);
    if (err != ESP_OK)
    {
        ESP_LOGE("app_nvs", "Failed to open NVS handle: %s", esp_err_to_name(err));
        return err;
    }
    err = nvs_set_blob(g_nvs_handle, key, data, data_size);
    if (err != ESP_OK)
    {
        ESP_LOGE("app_nvs", "Failed to set NVS blob: %s", esp_err_to_name(err));
        nvs_close(g_nvs_handle);
        return err;
    }
    err = nvs_commit(g_nvs_handle);
    if (err != ESP_OK)
    {
        ESP_LOGE("app_nvs", "Failed to commit NVS changes: %s", esp_err_to_name(err));
        nvs_close(g_nvs_handle);
        return err;
    }
    nvs_close(g_nvs_handle);
    return err;
}


esp_err_t app_nvs_get_blob(const char *key, void *data, size_t *data_size)
{
    esp_err_t err = ESP_OK;
    err = nvs_open("storage", NVS_READWRITE, &g_nvs_handle);
    if (err != ESP_OK)
    {
        ESP_LOGE("app_nvs", "Failed to open NVS handle: %s", esp_err_to_name(err));
        return err;
    }
    err = nvs_get_blob(g_nvs_handle, key, data, data_size);
    if ((err != ESP_OK) && (err != ESP_ERR_NVS_NOT_FOUND))
    {
        ESP_LOGE("app_nvs", "Failed to get NVS blob: %s", esp_err_to_name(err));
        nvs_close(g_nvs_handle);
        return err;
    }
    if (err == ESP_ERR_NVS_NOT_FOUND)
    {
        nvs_close(g_nvs_handle);
        return err;
    }
    nvs_close(g_nvs_handle);
    return err;
}

