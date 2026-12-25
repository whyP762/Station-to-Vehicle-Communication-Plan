#ifndef __APP_NVS_H__
#define __APP_NVS_H__

#include "nvs_flash.h"
#include <stdbool.h>
#include <stddef.h>
#include "esp_log.h"

bool app_nvs_init(void);
esp_err_t app_nvs_set_blob(const char *key, const void *data, size_t data_size);
esp_err_t app_nvs_get_blob(const char *key, void *data, size_t *data_size);

#endif // !__APP_NVS_H__