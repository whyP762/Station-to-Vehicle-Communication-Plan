#include "app_mdns.h"
#include "config_store.h"
#include "esp_log.h"
#include "mdns.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "app_mdns";
static char s_hostname[64] = "";
static char s_url[96] = "";

bool app_mdns_init(void)
{
    const Config_Role_t role = ConfigStore_GetRole();

    const char *host;
    const char *instance;
    if (role == CONFIG_ROLE_STATION)
    {
        host = "station";
        instance = "Bus Station";
    }
    else if (role == CONFIG_ROLE_VEHICLE)
    {
        host = "vehicle";
        instance = "Bus Vehicle";
    }
    else
    {
        host = "bus-node";
        instance = "Bus Node";
    }

    esp_err_t err = mdns_init();
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "mdns_init failed: %s", esp_err_to_name(err));
        return false;
    }

    err = mdns_hostname_set(host);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "mdns_hostname_set failed: %s", esp_err_to_name(err));
        return false;
    }

    err = mdns_instance_name_set(instance);
    if (err != ESP_OK)
    {
        ESP_LOGW(TAG, "mdns_instance_name_set failed: %s",
                 esp_err_to_name(err));
    }

    err = mdns_service_add(NULL, "_http", "_tcp", 80U, NULL, 0);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "mdns_service_add http failed: %s",
                 esp_err_to_name(err));
        return false;
    }

    snprintf(s_hostname, sizeof(s_hostname), "%s.local", host);
    snprintf(s_url, sizeof(s_url), "http://%s.local/", host);
    ESP_LOGI(TAG, "mDNS ready: %s", s_url);
    return true;
}

const char *app_mdns_get_hostname(void)
{
    return s_hostname;
}

const char *app_mdns_get_url(void)
{
    return s_url;
}
