#include "app_wifi.h"
#include "app_config.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include <string.h>

static const char *TAG = "app_wifi";
static esp_netif_t *s_ap_netif = NULL;

static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    (void)arg;
    (void)event_data;

    if (event_base != WIFI_EVENT)
    {
        return;
    }

    switch (event_id)
    {
    case WIFI_EVENT_AP_START:
        ESP_LOGI(TAG, "SoftAP started");
        break;
    case WIFI_EVENT_AP_STACONNECTED:
        ESP_LOGI(TAG, "Station connected to SoftAP");
        break;
    case WIFI_EVENT_AP_STADISCONNECTED:
        ESP_LOGI(TAG, "Station disconnected from SoftAP");
        break;
    default:
        break;
    }
}

bool app_wifi_init(void)
{
    esp_err_t err = esp_netif_init();
    if ((err != ESP_OK) && (err != ESP_ERR_INVALID_STATE))
    {
        ESP_LOGE(TAG, "esp_netif_init failed: %s", esp_err_to_name(err));
        return false;
    }

    err = esp_event_loop_create_default();
    if ((err != ESP_OK) && (err != ESP_ERR_INVALID_STATE))
    {
        ESP_LOGE(TAG, "esp_event_loop_create_default failed: %s",
                 esp_err_to_name(err));
        return false;
    }

    s_ap_netif = esp_netif_create_default_wifi_ap();
    if (!s_ap_netif)
    {
        ESP_LOGE(TAG, "esp_netif_create_default_wifi_ap failed");
        return false;
    }

    wifi_init_config_t init_cfg = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&init_cfg);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "esp_wifi_init failed: %s", esp_err_to_name(err));
        return false;
    }

    err = esp_event_handler_instance_register(WIFI_EVENT,
                                              ESP_EVENT_ANY_ID,
                                              &wifi_event_handler,
                                              NULL,
                                              NULL);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "register wifi event handler failed: %s",
                 esp_err_to_name(err));
        return false;
    }

    wifi_config_t ap_cfg;
    memset(&ap_cfg, 0, sizeof(ap_cfg));

    const char *ssid = APP_WIFI_AP_SSID;
    const char *password = APP_WIFI_AP_PASSWORD;
    const size_t ssid_len = strlen(ssid);
    const size_t password_len = strlen(password);

    if ((ssid_len == 0U) || (ssid_len >= sizeof(ap_cfg.ap.ssid)))
    {
        ESP_LOGE(TAG, "invalid AP SSID");
        return false;
    }
    if (password_len >= sizeof(ap_cfg.ap.password))
    {
        ESP_LOGE(TAG, "AP password too long");
        return false;
    }
    if ((password_len > 0U) && (password_len < 8U))
    {
        ESP_LOGE(TAG, "WPA2 password must be at least 8 characters");
        return false;
    }

    memcpy(ap_cfg.ap.ssid, ssid, ssid_len);
    ap_cfg.ap.ssid_len = (uint8_t)ssid_len;
    memcpy(ap_cfg.ap.password, password, password_len);
    ap_cfg.ap.channel = (uint8_t)APP_WIFI_AP_CHANNEL;
    ap_cfg.ap.max_connection = (uint8_t)APP_WIFI_AP_MAX_CONNECTION;
    ap_cfg.ap.authmode = (password_len == 0U) ? WIFI_AUTH_OPEN
                                              : WIFI_AUTH_WPA2_PSK;
    ap_cfg.ap.pmf_cfg.required = false;
    ap_cfg.ap.pmf_cfg.capable = true;

    err = esp_wifi_set_mode(WIFI_MODE_AP);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "esp_wifi_set_mode failed: %s", esp_err_to_name(err));
        return false;
    }

    err = esp_wifi_set_config(WIFI_IF_AP, &ap_cfg);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "esp_wifi_set_config(AP) failed: %s",
                 esp_err_to_name(err));
        return false;
    }

    err = esp_wifi_start();
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "esp_wifi_start failed: %s", esp_err_to_name(err));
        return false;
    }

    esp_netif_ip_info_t ip_info;
    if (esp_netif_get_ip_info(s_ap_netif, &ip_info) == ESP_OK)
    {
        ESP_LOGI(TAG, "SoftAP SSID=%s channel=%u IP=" IPSTR,
                 ssid, (unsigned)ap_cfg.ap.channel, IP2STR(&ip_info.ip));
    }
    else
    {
        ESP_LOGI(TAG, "SoftAP SSID=%s channel=%u",
                 ssid, (unsigned)ap_cfg.ap.channel);
    }
    return true;
}
