#include "app_wifi.h"
#include "app_config.h"
#include "config_store.h"
#include "esp_event.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include "lwip/inet.h"
#include <string.h>

static const char *TAG = "app_wifi";
static esp_netif_t *s_ap_netif = NULL;
static esp_netif_t *s_sta_netif = NULL;

static wifi_ap_record_t ap_record[APP_WIFI_DEFAULT_SCAN_LIST_SIZE] = {0};
static size_t current_ap_num = 0;
static bool s_scan_done = false;
static bool s_scan_started = false;

/* esp_event 任务只负责把事件放入这个小队列，业务处理统一在 app_wifi_poll() 主循环里做 */
#define APP_WIFI_EVENT_QUEUE_LEN      8U
#define APP_WIFI_MAX_EVENTS_PER_POLL  8U

typedef enum
{
    APP_WIFI_EVT_AP_START = 0,
    APP_WIFI_EVT_AP_STA_CONNECTED,
    APP_WIFI_EVT_AP_STA_DISCONNECTED,
    APP_WIFI_EVT_SCAN_DONE,
    APP_WIFI_EVT_STA_START,
    APP_WIFI_EVT_STA_CONNECTED,
    APP_WIFI_EVT_STA_DISCONNECTED,
    APP_WIFI_EVT_STA_GOT_IP
} AppWifiEventType_t;

typedef struct
{
    uint8_t type;
    int32_t data;
} AppWifiEvent_t;

static QueueHandle_t s_event_queue = NULL;

static void app_wifi_get_scan_records(wifi_ap_record_t *ap_info,
                                      size_t *num);
void app_wifi_scan_recordsForeach(void (*cb)(wifi_ap_record_t *cur));


void print_records(wifi_ap_record_t *cur)
{
    printf("ssid:%s\tRSSI:%d\n",cur->ssid,cur->rssi);
}

static void app_wifi_post_event(AppWifiEventType_t type, int32_t data)
{
    if (!s_event_queue)
    {
        return;
    }
    AppWifiEvent_t ev = {
        .type = (uint8_t)type,
        .data = data,
    };
    /* 事件回调里不阻塞，队列满就丢弃（后续可加计数/日志在消费者侧统计） */
    (void)xQueueSend(s_event_queue, &ev, 0);
}
static void app_wifi_fill_ap_config(Config_Role_t role, Config_Ap_t *ap)
{
    memset(ap, 0, sizeof(*ap));

    if (role == CONFIG_ROLE_STATION)
    {
        Config_Station_t station_cfg;
        if (ConfigStore_GetStationConfig(&station_cfg) &&
            (station_cfg.ap.ssid[0] != '\0'))
        {
            *ap = station_cfg.ap;
            return;
        }
        strncpy(ap->ssid, APP_WIFI_AP_SSID, sizeof(ap->ssid) - 1U);
        strncpy(ap->password, APP_WIFI_AP_PASSWORD,
                sizeof(ap->password) - 1U);
        ap->channel = (uint8_t)APP_WIFI_AP_CHANNEL;
    }
    else if (role == CONFIG_ROLE_VEHICLE)
    {
        Config_Ap_t vehicle_ap;
        if (ConfigStore_GetVehicleAp(&vehicle_ap) &&
            (vehicle_ap.ssid[0] != '\0'))
        {
            *ap = vehicle_ap;
            return;
        }
        strncpy(ap->ssid, APP_WIFI_VEHICLE_AP_SSID,
                sizeof(ap->ssid) - 1U);
        strncpy(ap->password, APP_WIFI_VEHICLE_AP_PASSWORD,
                sizeof(ap->password) - 1U);
        ap->channel = (uint8_t)APP_WIFI_VEHICLE_AP_CHANNEL;
    }
    else
    {
        strncpy(ap->ssid, APP_WIFI_AP_SSID, sizeof(ap->ssid) - 1U);
        strncpy(ap->password, APP_WIFI_AP_PASSWORD,
                sizeof(ap->password) - 1U);
        ap->channel = (uint8_t)APP_WIFI_AP_CHANNEL;
    }
}

static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    (void)arg;

    if (event_base == WIFI_EVENT)
    {
        switch (event_id)
        {
        case WIFI_EVENT_AP_START:
            app_wifi_post_event(APP_WIFI_EVT_AP_START, 0);
            break;
        case WIFI_EVENT_AP_STACONNECTED:
            app_wifi_post_event(APP_WIFI_EVT_AP_STA_CONNECTED, 0);
            break;
        case WIFI_EVENT_AP_STADISCONNECTED:
            app_wifi_post_event(APP_WIFI_EVT_AP_STA_DISCONNECTED, 0);
            break;
        case WIFI_EVENT_SCAN_DONE:
        {
            const wifi_event_sta_scan_done_t *done =
                (const wifi_event_sta_scan_done_t *)event_data;
            app_wifi_post_event(APP_WIFI_EVT_SCAN_DONE,
                                done ? (int32_t)done->status : 0);
            break;
        }
        case WIFI_EVENT_STA_START:
            app_wifi_post_event(APP_WIFI_EVT_STA_START, 0);
            break;
        case WIFI_EVENT_STA_CONNECTED:
            app_wifi_post_event(APP_WIFI_EVT_STA_CONNECTED, 0);
            break;
        case WIFI_EVENT_STA_DISCONNECTED:
        {
            const wifi_event_sta_disconnected_t *disc =
                (const wifi_event_sta_disconnected_t *)event_data;
            app_wifi_post_event(APP_WIFI_EVT_STA_DISCONNECTED,
                                disc ? (int32_t)disc->reason : 0);
            break;
        }
        default:
            break;
        }
    }
    else if ((event_base == IP_EVENT) && (event_id == IP_EVENT_STA_GOT_IP))
    {
        const ip_event_got_ip_t *got_ip =
            (const ip_event_got_ip_t *)event_data;
        app_wifi_post_event(APP_WIFI_EVT_STA_GOT_IP,
                            got_ip ? (int32_t)got_ip->ip_info.ip.addr : 0);
    }
}

static void app_wifi_handle_event(const AppWifiEvent_t *ev)
{
    switch ((AppWifiEventType_t)ev->type)
    {
    case APP_WIFI_EVT_AP_START:
        ESP_LOGI(TAG, "SoftAP started");
        break;
    case APP_WIFI_EVT_AP_STA_CONNECTED:
        ESP_LOGI(TAG, "Station connected to SoftAP");
        break;
    case APP_WIFI_EVT_AP_STA_DISCONNECTED:
        ESP_LOGI(TAG, "Station disconnected from SoftAP");
        break;
    case APP_WIFI_EVT_SCAN_DONE:
        s_scan_started = false;
        if (ev->data != 0)
        {
            ESP_LOGW(TAG, "WiFi scan failed status=%ld", (long)ev->data);
            break;
        }
        app_wifi_get_scan_records(ap_record, &current_ap_num);
        s_scan_done = true;
        ESP_LOGI(TAG, "WiFi scan done, AP count=%u",
                 (unsigned)current_ap_num);
        app_wifi_scan_recordsForeach(print_records);
        break;
    case APP_WIFI_EVT_STA_START:
        ESP_LOGI(TAG, "STA started");
        break;
    case APP_WIFI_EVT_STA_CONNECTED:
        ESP_LOGI(TAG, "STA connected to AP");
        break;
    case APP_WIFI_EVT_STA_DISCONNECTED:
        /* 后续在这里驱动重连状态机；reason 是 wifi_err_reason_t */
        ESP_LOGW(TAG, "STA disconnected reason=%ld", (long)ev->data);
        break;
    case APP_WIFI_EVT_STA_GOT_IP:
    {
        esp_ip4_addr_t ip = {
            .addr = (uint32_t)ev->data,
        };
        ESP_LOGI(TAG, "STA got IP " IPSTR, IP2STR(&ip));
        break;
    }
    default:
        break;
    }
}

void app_wifi_poll(void)
{
    if (!s_event_queue)
    {
        return;
    }
    for (uint8_t i = 0U; i < APP_WIFI_MAX_EVENTS_PER_POLL; i++)
    {
        AppWifiEvent_t ev;
        if (xQueueReceive(s_event_queue, &ev, 0) != pdTRUE)
        {
            break;
        }
        app_wifi_handle_event(&ev);
    }
}

bool app_wifi_init(void)
{
    if (!s_event_queue)
    {
        s_event_queue = xQueueCreate(APP_WIFI_EVENT_QUEUE_LEN,
                                     sizeof(AppWifiEvent_t));
        if (!s_event_queue)
        {
            ESP_LOGE(TAG, "create event queue failed");
            return false;
        }
    }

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
    Config_Role_t role = ConfigStore_GetRole();
    if (role == CONFIG_ROLE_VEHICLE)
    {
        s_sta_netif = esp_netif_create_default_wifi_sta();
        if (!s_sta_netif)
        {
            ESP_LOGE(TAG, "esp_netif_create_default_wifi_sta failed");
            return false;
        }
    }
    s_ap_netif = esp_netif_create_default_wifi_ap();
    if (!s_ap_netif)
    {
        ESP_LOGE(TAG, "esp_netif_create_default_wifi_ap failed");
        return false;
    }

    /* 车辆 APSTA：车辆自己的 SoftAP 使用独立网段 192.168.5.1/24，避免与站点 192.168.4.x 冲突 */
    if (role == CONFIG_ROLE_VEHICLE)
    {
        esp_netif_ip_info_t ap_ip;
        memset(&ap_ip, 0, sizeof(ap_ip));
        IP4_ADDR(&ap_ip.ip, 192, 168, 5, 1);
        IP4_ADDR(&ap_ip.gw, 192, 168, 5, 1);
        IP4_ADDR(&ap_ip.netmask, 255, 255, 255, 0);
        (void)esp_netif_dhcps_stop(s_ap_netif);
        err = esp_netif_set_ip_info(s_ap_netif, &ap_ip);
        if (err != ESP_OK)
        {
            ESP_LOGE(TAG, "vehicle AP set ip failed: %s",
                     esp_err_to_name(err));
            return false;
        }
        err = esp_netif_dhcps_start(s_ap_netif);
        if (err != ESP_OK)
        {
            ESP_LOGW(TAG, "vehicle AP dhcps start failed: %s",
                     esp_err_to_name(err));
        }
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
    err = esp_event_handler_instance_register(IP_EVENT,
                                              IP_EVENT_STA_GOT_IP,
                                              &wifi_event_handler,
                                              NULL,
                                              NULL);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "register ip event handler failed: %s",
                 esp_err_to_name(err));
        return false;
    }

    wifi_config_t ap_cfg;
    memset(&ap_cfg, 0, sizeof(ap_cfg));

    Config_Ap_t ap_info;
    app_wifi_fill_ap_config(role, &ap_info);
    const char *ssid = ap_info.ssid;
    const char *password = ap_info.password;
    const uint8_t channel = ap_info.channel;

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
    ap_cfg.ap.channel = channel;
    ap_cfg.ap.max_connection = (uint8_t)APP_WIFI_AP_MAX_CONNECTION;
    ap_cfg.ap.authmode = (password_len == 0U) ? WIFI_AUTH_OPEN
                                              : WIFI_AUTH_WPA2_PSK;
    ap_cfg.ap.pmf_cfg.required = false;
    ap_cfg.ap.pmf_cfg.capable = true;

    err = esp_wifi_set_mode((role == CONFIG_ROLE_VEHICLE) ? WIFI_MODE_APSTA
                                                          : WIFI_MODE_AP);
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

void app_wifi_scan_start(void)
{
    if ((ConfigStore_GetRole() != CONFIG_ROLE_VEHICLE) ||
        s_scan_started || s_scan_done)
    {
        return;
    }
    esp_err_t err = esp_wifi_scan_start(NULL, false);
    if (err == ESP_OK)
    {
        s_scan_started = true;
    }
    else if (err != ESP_ERR_WIFI_STATE)
    {
        ESP_LOGW(TAG, "esp_wifi_scan_start failed: %s",
                 esp_err_to_name(err));
    }
}

void app_wifi_scan_stop(void)
{
    (void)esp_wifi_scan_stop();
    s_scan_started = false;
}


/**
 * @brief    把数据拿到全局ap缓冲区
 *
 * @param    ap_info   function of param
 * @param    num       function of param
 */
static void app_wifi_get_scan_records(wifi_ap_record_t *ap_info, size_t *num)
{
    if (!ap_info || !num)
    {
        ESP_LOGE(TAG, "ap_info and/or num is nullptr");
        return;
    }
    *num = 0U;

    uint16_t total_num = 0U;
    esp_err_t err = esp_wifi_scan_get_ap_num(&total_num);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to get ap number: %s", esp_err_to_name(err));
        return;
    }
    if (total_num > APP_WIFI_DEFAULT_SCAN_LIST_SIZE)
    {
        ESP_LOGW(TAG, "AP total=%u exceeds buffer=%u, truncating",
                 (unsigned)total_num,
                 (unsigned)APP_WIFI_DEFAULT_SCAN_LIST_SIZE);
    }

    uint16_t record_num = APP_WIFI_DEFAULT_SCAN_LIST_SIZE;
    err = esp_wifi_scan_get_ap_records(&record_num, ap_info);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to get ap list: %s", esp_err_to_name(err));
        return;
    }
    /* 以 get_ap_records 实际返回数量为准，不能超过数组容量 */
    *num = (size_t)record_num;
}

void app_wifi_scan_recordsForeach(void (*cb)(wifi_ap_record_t *cur))
{
    if (!s_scan_done)
    {
        return;
    }
    s_scan_done = false;

    if (!cb)
    {
        ESP_LOGW(TAG, "callback function is nullptr");
        return;
    }
    const size_t count = (current_ap_num > APP_WIFI_DEFAULT_SCAN_LIST_SIZE)
                             ? APP_WIFI_DEFAULT_SCAN_LIST_SIZE
                             : current_ap_num;
    for (size_t i = 0; i < count; i++)
    {
        cb(&ap_record[i]);
    }
}
