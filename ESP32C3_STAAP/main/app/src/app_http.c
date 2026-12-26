#include "app_http.h"
#include "app_commands.h"
#include "app_config.h"
#include "app_html.h"
#include "app_mdns.h"
#include "config_store.h"
#include "cJSON.h"
#include "esp_flash.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "esp_system.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static httpd_handle_t s_server = NULL;
static const char *TAG = "app_http";
static char s_status_json[8192];
static char s_debug_info_json[1280];
static char s_debug_buf[12288];
static Config_Station_t s_station_scratch;
static Route_Node_t s_vehicle_scratch;
static volatile bool s_restart_pending = false;
static volatile TickType_t s_restart_at = 0U;

typedef struct
{
    char *buf;
    size_t size;
    size_t len;
    bool overflow;
} json_writer_t;

static void jw_station_array(json_writer_t *w, const Station_List_t *list,
                             bool include_password);

static void jw_putc(json_writer_t *w, char c)
{
    if ((w->len + 1U) >= w->size)
    {
        w->overflow = true;
        return;
    }
    w->buf[w->len++] = c;
    w->buf[w->len] = '\0';
}

static void jw_puts(json_writer_t *w, const char *s)
{
    while (*s != '\0')
    {
        jw_putc(w, *s++);
    }
}

static void jw_printf(json_writer_t *w, const char *fmt, ...)
{
    if (w->overflow || ((w->len + 1U) >= w->size))
    {
        w->overflow = true;
        return;
    }

    const size_t avail = w->size - w->len;
    va_list args;
    va_start(args, fmt);
    const int n = vsnprintf(w->buf + w->len, avail, fmt, args);
    va_end(args);

    if (n < 0)
    {
        w->overflow = true;
        return;
    }
    if ((size_t)n >= avail)
    {
        w->len = w->size - 1U;
        w->overflow = true;
        return;
    }
    w->len += (size_t)n;
}

static void jw_string(json_writer_t *w, const char *s)
{
    if (!s)
    {
        jw_puts(w, "\"\"");
        return;
    }

    jw_putc(w, '"');
    for (; *s != '\0'; s++)
    {
        const unsigned char c = (unsigned char)*s;
        if ((c == '"') || (c == '\\'))
        {
            jw_putc(w, '\\');
            jw_putc(w, (char)c);
        }
        else if (c == '\n')
        {
            jw_puts(w, "\\n");
        }
        else if (c == '\r')
        {
            jw_puts(w, "\\r");
        }
        else if (c == '\t')
        {
            jw_puts(w, "\\t");
        }
        else if (c < 0x20U)
        {
            jw_printf(w, "\\u%04x", (unsigned)c);
        }
        else
        {
            jw_putc(w, (char)c);
        }
    }
    jw_putc(w, '"');
}

static const char *role_to_name(Config_Role_t role)
{
    switch (role)
    {
    case CONFIG_ROLE_STATION:
        return "站点";
    case CONFIG_ROLE_VEHICLE:
        return "车辆";
    default:
        return "未配置";
    }
}

static void jw_ap_config(json_writer_t *w, const Config_Ap_t *ap)
{
    jw_puts(w, "{\"ssid\":");
    jw_string(w, ap->ssid);
    jw_puts(w, ",\"password\":");
    jw_string(w, ap->password);
    jw_printf(w, ",\"channel\":%u}", (unsigned)ap->channel);
}

static esp_err_t index_get_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html;charset=utf-8");
    return httpd_resp_send(req, APP_HTML_INDEX, HTTPD_RESP_USE_STRLEN);
}

static void jw_station_names(json_writer_t *w, const Station_List_t *list)
{
    jw_putc(w, '[');
    if (list && list->isInited)
    {
        Station_Index_t index = list->head_index;
        size_t steps = 0U;
        bool first = true;
        while ((index != STATION_NEXT_INDEX_NULL) &&
               (index < STATION_NODE_MAX_COUNT) &&
               (steps < list->count))
        {
            const Station_Node_t *station = &list->node[index];
            if (!station->isValid)
            {
                break;
            }
            if (!first)
            {
                jw_putc(w, ',');
            }
            first = false;
            jw_string(w, station->name);
            index = station->next_index;
            steps++;
        }
    }
    jw_putc(w, ']');
}

static esp_err_t status_get_handler(httpd_req_t *req)
{
    json_writer_t w = {
        .buf = s_status_json,
        .size = sizeof(s_status_json),
        .len = 0U,
        .overflow = false,
    };
    s_status_json[0] = '\0';

    const Config_Role_t role = ConfigStore_GetRole();

    jw_printf(&w, "{\"role\":%u,\"role_name\":", (unsigned)role);
    jw_string(&w, role_to_name(role));
    jw_printf(&w, ",\"link_ready\":%s",
              AppCommands_IsLinkReady() ? "true" : "false");

    if (role == CONFIG_ROLE_STATION)
    {
        jw_puts(&w, ",\"routes\":[");
        if (ConfigStore_GetStationConfig(&s_station_scratch))
        {
            uint8_t route_count = s_station_scratch.route_count;
            if (route_count > CMD_MAX_ROUTES)
            {
                route_count = CMD_MAX_ROUTES;
            }
            for (uint8_t i = 0U; i < route_count; i++)
            {
                if (i > 0U)
                {
                    jw_putc(&w, ',');
                }
                jw_puts(&w, "{\"name\":");
                jw_string(&w, s_station_scratch.routes[i].name);
                jw_putc(&w, '}');
            }
        }
        jw_puts(&w, "],\"route\":null}");
    }
    else if (role == CONFIG_ROLE_VEHICLE)
    {
        jw_puts(&w, ",\"routes\":[],\"route\":");
        if (ConfigStore_GetVehicleConfig(&s_vehicle_scratch) &&
            s_vehicle_scratch.isValid)
        {
            jw_puts(&w, "{\"name\":");
            jw_string(&w, s_vehicle_scratch.name);
            jw_puts(&w, ",\"forward\":");
            jw_station_names(&w,
                             &s_vehicle_scratch.stations[STATION_DIR_FORWARD]);
            jw_puts(&w, ",\"reverse\":");
            jw_station_names(&w,
                             &s_vehicle_scratch.stations[STATION_DIR_REVERSE]);
            jw_putc(&w, '}');
        }
        else
        {
            jw_puts(&w, "null");
        }
        jw_putc(&w, '}');
    }
    else
    {
        jw_puts(&w, ",\"routes\":[],\"route\":null}");
    }

    if (w.overflow)
    {
        ESP_LOGW(TAG, "status JSON overflow");
        return httpd_resp_send_500(req);
    }

    httpd_resp_set_type(req, "application/json;charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, s_status_json, (ssize_t)w.len);
}

/* ======================== 调试配置接口 ======================== */

static esp_err_t send_json_response(httpd_req_t *req, const char *status,
                                    const char *body)
{
    if (status != NULL)
    {
        httpd_resp_set_status(req, status);
    }
    httpd_resp_set_type(req, "application/json;charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, body, HTTPD_RESP_USE_STRLEN);
}

static bool debug_is_authorized(httpd_req_t *req)
{
    char auth[96];
    const size_t len = httpd_req_get_hdr_value_len(req, "Authorization");
    if ((len == 0U) || (len >= sizeof(auth)))
    {
        return false;
    }
    if (httpd_req_get_hdr_value_str(req, "Authorization",
                                    auth, sizeof(auth)) != ESP_OK)
    {
        return false;
    }

    static const char prefix[] = "Bearer ";
    if (strncmp(auth, prefix, sizeof(prefix) - 1U) != 0)
    {
        return false;
    }
    return strcmp(auth + (sizeof(prefix) - 1U), APP_DEBUG_TOKEN) == 0;
}

static esp_err_t send_unauthorized(httpd_req_t *req)
{
    ESP_LOGW(TAG, "Unauthorized debug request");
    httpd_resp_set_hdr(req, "WWW-Authenticate", "Bearer");
    return send_json_response(req, "401 Unauthorized",
                              "{\"ok\":false,\"error\":\"unauthorized\"}");
}

static esp_err_t debug_page_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html;charset=utf-8");
    return httpd_resp_send(req, APP_HTML_DEBUG, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t debug_info_handler(httpd_req_t *req)
{
    if (!debug_is_authorized(req))
    {
        return send_unauthorized(req);
    }

    uint32_t flash_size = 0U;
    (void)esp_flash_get_size(NULL, &flash_size);

    const esp_partition_t *app_part = esp_partition_find_first(
        ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, NULL);
    const esp_partition_t *nvs_part = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, NULL);

    nvs_stats_t stats;
    memset(&stats, 0, sizeof(stats));
    const bool nvs_ok = (nvs_get_stats(NULL, &stats) == ESP_OK);

    const Config_Role_t role = ConfigStore_GetRole();
    Command_CfgData_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    const bool cfg_ok = ConfigStore_GetCfgData(&cfg);
    const uint16_t node_id = ConfigStore_GetNodeId();

    const char *ap_ssid = APP_WIFI_AP_SSID;
    uint8_t ap_channel = (uint8_t)APP_WIFI_AP_CHANNEL;
    const char *ap_ip = "192.168.4.1";
    Config_Station_t station_info;
    Config_Ap_t vehicle_ap;
    if ((role == CONFIG_ROLE_STATION) &&
        ConfigStore_GetStationConfig(&station_info) &&
        (station_info.ap.ssid[0] != '\0'))
    {
        ap_ssid = station_info.ap.ssid;
        ap_channel = station_info.ap.channel;
    }
    else if (role == CONFIG_ROLE_VEHICLE)
    {
        ap_ip = "192.168.5.1";
        if (ConfigStore_GetVehicleAp(&vehicle_ap) &&
            (vehicle_ap.ssid[0] != '\0'))
        {
            ap_ssid = vehicle_ap.ssid;
            ap_channel = vehicle_ap.channel;
        }
        else
        {
            ap_ssid = APP_WIFI_VEHICLE_AP_SSID;
            ap_channel = (uint8_t)APP_WIFI_VEHICLE_AP_CHANNEL;
        }
    }

    uint32_t active_blob_size = 0U;
    const char *active_blob_type = "none";
    if (role == CONFIG_ROLE_STATION)
    {
        active_blob_size = (uint32_t)sizeof(Config_Station_t);
        active_blob_type = "station";
    }
    else if (role == CONFIG_ROLE_VEHICLE)
    {
        active_blob_size = (uint32_t)sizeof(Route_Node_t);
        active_blob_type = "vehicle";
    }
    else if (role == CONFIG_ROLE_UNKNOWN)
    {
        active_blob_type = "unknown";
    }

    const size_t nvs_used_entries = nvs_ok ? stats.used_entries : 0U;
    const size_t nvs_total_entries = nvs_ok ? stats.total_entries : 0U;
    const size_t nvs_free_entries = nvs_ok ? stats.free_entries : 0U;
    const size_t nvs_available_entries = nvs_ok ? stats.available_entries : 0U;
    const uint32_t nvs_entry_size = 32U;

    json_writer_t w = {
        .buf = s_debug_info_json,
        .size = sizeof(s_debug_info_json),
        .len = 0U,
        .overflow = false,
    };
    s_debug_info_json[0] = '\0';

    jw_printf(&w, "{\"role\":%u,\"role_name\":", (unsigned)role);
    jw_string(&w, role_to_name(role));
    jw_printf(&w, ",\"node_id\":%u,\"config_version\":%lu",
              (unsigned)node_id,
              (unsigned long)(cfg_ok ? cfg.config_version : 0UL));
    jw_puts(&w, ",\"ap_ssid\":");
    jw_string(&w, ap_ssid);
    jw_printf(&w, ",\"ap_ip\":\"%s\",\"ap_channel\":%u",
              ap_ip, (unsigned)ap_channel);
    jw_puts(&w, ",\"mdns_host\":");
    jw_string(&w, app_mdns_get_hostname());
    jw_puts(&w, ",\"mdns_url\":");
    jw_string(&w, app_mdns_get_url());
    jw_printf(&w,
              ",\"flash_total\":%lu,\"app_partition_size\":%lu,\"nvs_partition_size\":%lu",
              (unsigned long)flash_size,
              (unsigned long)(app_part ? app_part->size : 0U),
              (unsigned long)(nvs_part ? nvs_part->size : 0U));
    jw_printf(&w,
              ",\"nvs_total_entries\":%u,\"nvs_used_entries\":%u,\"nvs_free_entries\":%u,\"nvs_available_entries\":%u,\"nvs_namespace_count\":%u,\"nvs_entry_size\":%u,\"nvs_total_bytes\":%lu,\"nvs_used_bytes\":%lu",
              (unsigned)nvs_total_entries,
              (unsigned)nvs_used_entries,
              (unsigned)nvs_free_entries,
              (unsigned)nvs_available_entries,
              (unsigned)(nvs_ok ? stats.namespace_count : 0U),
              (unsigned)nvs_entry_size,
              (unsigned long)(nvs_total_entries * nvs_entry_size),
              (unsigned long)(nvs_used_entries * nvs_entry_size));
    jw_printf(&w,
              ",\"active_blob_type\":\"%s\",\"active_blob_size\":%lu",
              active_blob_type, (unsigned long)active_blob_size);
    jw_printf(&w, ",\"free_heap\":%lu,\"min_free_heap\":%lu",
              (unsigned long)esp_get_free_heap_size(),
              (unsigned long)esp_get_minimum_free_heap_size());
    jw_printf(&w,
              ",\"limits\":{\"max_routes\":%u,\"max_stations_per_dir\":%u,\"route_name_len\":%u,\"station_name_len\":%u,\"ap_name_len\":%u,\"ap_password_len\":%u,\"ip_len\":%u}",
              (unsigned)CMD_MAX_ROUTES,
              (unsigned)STATION_NODE_MAX_COUNT,
              (unsigned)ROUTE_NAME_MAX_LEN,
              (unsigned)STATION_NAME_MAX_LEN,
              (unsigned)STATION_AP_NAME_MAX_LEN,
              (unsigned)STATION_AP_PASSWORD_MAX_LEN,
              (unsigned)STATION_IP_ADDRESS_MAX_LEN);
    jw_printf(&w,
              ",\"struct_sizes\":{\"baseinfo\":%u,\"station\":%u,\"vehicle\":%u}}",
              (unsigned)sizeof(ConfigBaseinfo_t),
              (unsigned)sizeof(Config_Station_t),
              (unsigned)sizeof(Route_Node_t));

    if (w.overflow)
    {
        return httpd_resp_send_500(req);
    }
    return send_json_response(req, NULL, s_debug_info_json);
}

static void jw_station_array(json_writer_t *w, const Station_List_t *list,
                             bool include_password)
{
    jw_putc(w, '[');
    if (list && list->isInited)
    {
        Station_Index_t index = list->head_index;
        size_t steps = 0U;
        bool first = true;
        while ((index != STATION_NEXT_INDEX_NULL) &&
               (index < STATION_NODE_MAX_COUNT) &&
               (steps < list->count))
        {
            const Station_Node_t *station = &list->node[index];
            if (!station->isValid)
            {
                break;
            }
            if (!first)
            {
                jw_putc(w, ',');
            }
            first = false;

            jw_printf(w, "{\"station_id\":%u,\"name\":",
                      (unsigned)station->id);
            jw_string(w, station->name);
            jw_puts(w, ",\"ap_name\":");
            jw_string(w, station->AP_name);
            if (include_password)
            {
                jw_puts(w, ",\"ap_password\":");
                jw_string(w, station->AP_password);
            }
            jw_puts(w, ",\"ip_address\":");
            jw_string(w, station->IP_address);
            jw_putc(w, '}');

            index = station->next_index;
            steps++;
        }
    }
    jw_putc(w, ']');
}

static esp_err_t debug_config_handler(httpd_req_t *req)
{
    if (!debug_is_authorized(req))
    {
        return send_unauthorized(req);
    }

    const Config_Role_t role = ConfigStore_GetRole();
    Command_CfgData_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    const bool cfg_ok = ConfigStore_GetCfgData(&cfg);
    const uint16_t node_id = ConfigStore_GetNodeId();
    const uint32_t config_version = cfg_ok ? cfg.config_version : 0U;

    json_writer_t w = {
        .buf = s_debug_buf,
        .size = sizeof(s_debug_buf),
        .len = 0U,
        .overflow = false,
    };
    s_debug_buf[0] = '\0';

    if (role == CONFIG_ROLE_STATION)
    {
        if (!ConfigStore_GetStationConfig(&s_station_scratch))
        {
            return httpd_resp_send_500(req);
        }

        jw_printf(&w, "{\"role\":\"station\",\"node_id\":%u,\"config_version\":%lu,\"ap\":",
                  (unsigned)node_id, (unsigned long)config_version);
        jw_ap_config(&w, &s_station_scratch.ap);
        jw_puts(&w, ",\"routes\":[");
        for (uint8_t i = 0U; i < s_station_scratch.route_count; i++)
        {
            if (i > 0U)
            {
                jw_putc(&w, ',');
            }
            jw_printf(&w, "{\"route_id\":%u,\"name\":",
                      (unsigned)s_station_scratch.routes[i].route_id);
            jw_string(&w, s_station_scratch.routes[i].name);
            jw_putc(&w, '}');
        }
        jw_puts(&w, "]}");
    }
    else if (role == CONFIG_ROLE_VEHICLE)
    {
        if (!ConfigStore_GetVehicleConfig(&s_vehicle_scratch))
        {
            return httpd_resp_send_500(req);
        }

        Config_Ap_t vehicle_ap;
        if (!ConfigStore_GetVehicleAp(&vehicle_ap))
        {
            memset(&vehicle_ap, 0, sizeof(vehicle_ap));
            strncpy(vehicle_ap.ssid, APP_WIFI_VEHICLE_AP_SSID,
                    sizeof(vehicle_ap.ssid) - 1U);
            strncpy(vehicle_ap.password, APP_WIFI_VEHICLE_AP_PASSWORD,
                    sizeof(vehicle_ap.password) - 1U);
            vehicle_ap.channel = (uint8_t)APP_WIFI_VEHICLE_AP_CHANNEL;
        }

        jw_printf(&w, "{\"role\":\"vehicle\",\"node_id\":%u,\"config_version\":%lu,\"ap\":",
                  (unsigned)node_id, (unsigned long)config_version);
        jw_ap_config(&w, &vehicle_ap);
        jw_printf(&w, ",\"route\":{\"route_id\":%u,\"name\":",
                  (unsigned)s_vehicle_scratch.id);
        jw_string(&w, s_vehicle_scratch.name);
        jw_puts(&w, ",\"forward\":");
        jw_station_array(&w,
                         &s_vehicle_scratch.stations[STATION_DIR_FORWARD],
                         true);
        jw_puts(&w, ",\"reverse\":");
        jw_station_array(&w,
                         &s_vehicle_scratch.stations[STATION_DIR_REVERSE],
                         true);
        jw_puts(&w, "}}");
    }
    else
    {
        Config_Ap_t default_ap;
        memset(&default_ap, 0, sizeof(default_ap));
        strncpy(default_ap.ssid, APP_WIFI_AP_SSID,
                sizeof(default_ap.ssid) - 1U);
        strncpy(default_ap.password, APP_WIFI_AP_PASSWORD,
                sizeof(default_ap.password) - 1U);
        default_ap.channel = (uint8_t)APP_WIFI_AP_CHANNEL;

        jw_printf(&w, "{\"role\":\"unknown\",\"node_id\":%u,\"config_version\":%lu,\"ap\":",
                  (unsigned)node_id, (unsigned long)config_version);
        jw_ap_config(&w, &default_ap);
        jw_puts(&w, ",\"routes\":[]}");
    }

    if (w.overflow)
    {
        ESP_LOGW(TAG, "debug config JSON overflow");
        return httpd_resp_send_500(req);
    }
    return send_json_response(req, NULL, s_debug_buf);
}

static bool json_get_string_optional(const cJSON *obj, const char *key,
                                     char *dst, size_t dst_size)
{
    if (!dst || (dst_size == 0U))
    {
        return false;
    }
    dst[0] = '\0';

    const cJSON *item = cJSON_GetObjectItemCaseSensitive(obj, key);
    if ((item == NULL) || cJSON_IsNull(item))
    {
        return true;
    }
    if (!cJSON_IsString(item) || !item->valuestring)
    {
        return false;
    }

    const size_t len = strlen(item->valuestring);
    if (len >= dst_size)
    {
        return false;
    }
    memcpy(dst, item->valuestring, len + 1U);
    return true;
}

static bool json_get_u16(const cJSON *obj, const char *key, uint16_t *out)
{
    if (!out)
    {
        return false;
    }
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (!cJSON_IsNumber(item))
    {
        return false;
    }
    if ((item->valuedouble < 0.0) || (item->valuedouble > 65535.0))
    {
        return false;
    }
    if ((double)item->valueint != item->valuedouble)
    {
        return false;
    }
    *out = (uint16_t)item->valueint;
    return true;
}

static bool json_get_role(const cJSON *root, Config_Role_t *out)
{
    if (!out)
    {
        return false;
    }
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(root, "role");
    if (cJSON_IsString(item) && item->valuestring)
    {
        if (strcmp(item->valuestring, "station") == 0)
        {
            *out = CONFIG_ROLE_STATION;
            return true;
        }
        if (strcmp(item->valuestring, "vehicle") == 0)
        {
            *out = CONFIG_ROLE_VEHICLE;
            return true;
        }
        return false;
    }
    if (cJSON_IsNumber(item))
    {
        if (item->valueint == CONFIG_ROLE_STATION)
        {
            *out = CONFIG_ROLE_STATION;
            return true;
        }
        if (item->valueint == CONFIG_ROLE_VEHICLE)
        {
            *out = CONFIG_ROLE_VEHICLE;
            return true;
        }
    }
    return false;
}

static bool build_ap_config(const cJSON *root, Config_Ap_t *out)
{
    memset(out, 0, sizeof(*out));
    const cJSON *ap = cJSON_GetObjectItemCaseSensitive(root, "ap");
    if (!cJSON_IsObject(ap))
    {
        return false;
    }
    uint16_t ap_channel = 0U;
    if (!json_get_string_optional(ap, "ssid", out->ssid,
                                  sizeof(out->ssid)) ||
        !json_get_string_optional(ap, "password", out->password,
                                  sizeof(out->password)) ||
        !json_get_u16(ap, "channel", &ap_channel) ||
        (ap_channel > 255U))
    {
        return false;
    }
    out->channel = (uint8_t)ap_channel;
    return true;
}

static bool build_station_config(const cJSON *root, Config_Station_t *out)
{
    memset(out, 0, sizeof(*out));
    if (!build_ap_config(root, &out->ap))
    {
        return false;
    }

    const cJSON *routes = cJSON_GetObjectItemCaseSensitive(root, "routes");
    if (!cJSON_IsArray(routes))
    {
        return false;
    }

    const int count = cJSON_GetArraySize(routes);
    if ((count < 0) || (count > (int)CMD_MAX_ROUTES))
    {
        return false;
    }

    int index = 0;
    const cJSON *item = NULL;
    cJSON_ArrayForEach(item, routes)
    {
        if (!cJSON_IsObject(item))
        {
            return false;
        }
        uint16_t route_id = 0U;
        if (!json_get_u16(item, "route_id", &route_id) ||
            (route_id == ROUTE_ID_INVALID))
        {
            return false;
        }
        for (int j = 0; j < index; j++)
        {
            if (out->routes[j].route_id == (Route_ID_t)route_id)
            {
                return false;
            }
        }

        out->routes[index].route_id = (Route_ID_t)route_id;
        if (!json_get_string_optional(item, "name",
                                      out->routes[index].name,
                                      sizeof(out->routes[index].name)))
        {
            return false;
        }
        index++;
    }

    out->route_count = (uint8_t)index;
    return true;
}

static bool build_station_node(const cJSON *item, Station_Node_t *station)
{
    memset(station, 0, sizeof(*station));
    if (!cJSON_IsObject(item))
    {
        return false;
    }

    uint16_t id = 0U;
    if (!json_get_u16(item, "station_id", &id) ||
        (id == STATION_ID_INVALID))
    {
        return false;
    }
    station->id = (Station_ID_t)id;

    if (!json_get_string_optional(item, "name", station->name,
                                  sizeof(station->name)) ||
        !json_get_string_optional(item, "ap_name", station->AP_name,
                                  sizeof(station->AP_name)) ||
        !json_get_string_optional(item, "ap_password", station->AP_password,
                                  sizeof(station->AP_password)) ||
        !json_get_string_optional(item, "ip_address", station->IP_address,
                                  sizeof(station->IP_address)))
    {
        return false;
    }
    station->isValid = true;
    return true;
}

static bool build_vehicle_config(const cJSON *root, Route_Node_t *route)
{
    memset(route, 0, sizeof(*route));
    const cJSON *r = cJSON_GetObjectItemCaseSensitive(root, "route");
    if (!cJSON_IsObject(r))
    {
        return false;
    }

    uint16_t route_id = 0U;
    if (!json_get_u16(r, "route_id", &route_id) ||
        (route_id == ROUTE_ID_INVALID))
    {
        return false;
    }
    route->id = (Route_ID_t)route_id;
    if (!json_get_string_optional(r, "name", route->name,
                                  sizeof(route->name)))
    {
        return false;
    }
    if (!Station_List_Init(&route->stations[STATION_DIR_FORWARD]) ||
        !Station_List_Init(&route->stations[STATION_DIR_REVERSE]))
    {
        return false;
    }
    route->isValid = true;

    static const char *const dir_keys[2] = { "forward", "reverse" };
    for (uint8_t d = 0U; d < 2U; d++)
    {
        const cJSON *arr = cJSON_GetObjectItemCaseSensitive(r, dir_keys[d]);
        if ((arr == NULL) || cJSON_IsNull(arr))
        {
            continue;
        }
        if (!cJSON_IsArray(arr) ||
            (cJSON_GetArraySize(arr) > (int)STATION_NODE_MAX_COUNT))
        {
            return false;
        }

        const cJSON *item = NULL;
        cJSON_ArrayForEach(item, arr)
        {
            Station_Node_t station;
            if (!build_station_node(item, &station))
            {
                return false;
            }
            if (!Route_Station_Append(route, (Station_Direction_t)d, &station))
            {
                return false;
            }
        }
    }
    return true;
}

static esp_err_t debug_post_handler(httpd_req_t *req)
{
    if (!debug_is_authorized(req))
    {
        ESP_LOGW(TAG, "Unauthorized /debug request");
        httpd_resp_set_hdr(req, "WWW-Authenticate", "Bearer");
        return send_json_response(req, "401 Unauthorized",
                                  "{\"ok\":false,\"error\":\"unauthorized\"}");
    }

    if (req->content_len == 0U)
    {
        return send_json_response(req, "400 Bad Request",
                                  "{\"ok\":false,\"error\":\"empty body\"}");
    }
    if (req->content_len >= sizeof(s_debug_buf))
    {
        return send_json_response(req, "413 Payload Too Large",
                                  "{\"ok\":false,\"error\":\"body too large\"}");
    }

    size_t received = 0U;
    int retry = 0;
    while (received < req->content_len)
    {
        const int ret = httpd_req_recv(req, s_debug_buf + received,
                                       req->content_len - received);
        if (ret == HTTPD_SOCK_ERR_TIMEOUT)
        {
            if (++retry >= 3)
            {
                return ESP_FAIL;
            }
            continue;
        }
        if (ret <= 0)
        {
            return ESP_FAIL;
        }
        received += (size_t)ret;
    }
    s_debug_buf[received] = '\0';

    cJSON *root = cJSON_Parse(s_debug_buf);
    if (!root)
    {
        return send_json_response(req, "400 Bad Request",
                                  "{\"ok\":false,\"error\":\"invalid json\"}");
    }

    const char *error = NULL;
    Config_Role_t role = CONFIG_ROLE_UNKNOWN;
    uint16_t node_id = 0U;
    uint32_t new_version = 0U;
    bool saved = false;

    if (!json_get_role(root, &role) ||
        !json_get_u16(root, "node_id", &node_id))
    {
        error = "invalid role or node_id";
    }
    else if (role == CONFIG_ROLE_STATION)
    {
        if (!build_station_config(root, &s_station_scratch))
        {
            error = "invalid station config";
        }
        else
        {
            saved = ConfigStore_UpdateStation(&s_station_scratch,
                                              node_id, &new_version);
        }
    }
    else if (role == CONFIG_ROLE_VEHICLE)
    {
        Config_Ap_t vehicle_ap;
        if (!build_vehicle_config(root, &s_vehicle_scratch) ||
            !build_ap_config(root, &vehicle_ap))
        {
            error = "invalid vehicle config";
        }
        else
        {
            saved = ConfigStore_UpdateVehicle(&s_vehicle_scratch,
                                              &vehicle_ap,
                                              node_id, &new_version);
        }
    }
    else
    {
        error = "unsupported role";
    }

    cJSON_Delete(root);

    if (error != NULL)
    {
        char body[128];
        snprintf(body, sizeof(body),
                 "{\"ok\":false,\"error\":\"%s\"}", error);
        return send_json_response(req, "400 Bad Request", body);
    }
    if (!saved)
    {
        return send_json_response(req, "500 Internal Server Error",
                                  "{\"ok\":false,\"error\":\"nvs save failed\"}");
    }

    /* 先把响应发出去，主循环在倒计时结束后再复位 */
    s_restart_at = xTaskGetTickCount() +
                   pdMS_TO_TICKS(APP_HTTP_RESTART_DELAY_MS);
    s_restart_pending = true;

    char body[160];
    snprintf(body, sizeof(body),
             "{\"ok\":true,\"role\":%u,\"node_id\":%u,"
             "\"config_version\":%lu,\"restart_in_ms\":%lu}",
             (unsigned)role, (unsigned)node_id,
             (unsigned long)new_version,
             (unsigned long)APP_HTTP_RESTART_DELAY_MS);
    return send_json_response(req, NULL, body);
}

void app_http_poll(void)
{
    if (!s_restart_pending)
    {
        return;
    }
    const TickType_t now = xTaskGetTickCount();
    if ((TickType_t)(now - s_restart_at) >= 0x80000000U)
    {
        return;
    }
    s_restart_pending = false;
    ESP_LOGI(TAG, "Restarting to apply new NVS config");
    esp_restart();
}

#define APP_HTTP_URI_ENTRY(path, http_method, fn) \
    { .uri = (path), .method = (http_method), .handler = (fn) },

static httpd_uri_t s_uris[] = {
    APP_HTTP_SERVER_LIST(APP_HTTP_URI_ENTRY)
};

#undef APP_HTTP_URI_ENTRY

void app_http_init(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 6144;
    config.lru_purge_enable = true;

    esp_err_t err = httpd_start(&s_server, &config);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to start HTTP server: %s", esp_err_to_name(err));
        return;
    }

    const size_t uri_count = sizeof(s_uris) / sizeof(s_uris[0]);
    for (size_t i = 0U; i < uri_count; i++)
    {
        err = httpd_register_uri_handler(s_server, &s_uris[i]);
        if (err != ESP_OK)
        {
            ESP_LOGE(TAG, "Failed to register URI %s: %s",
                     s_uris[i].uri, esp_err_to_name(err));
            return;
        }
    }

    ESP_LOGI(TAG, "HTTP server started on port %d", config.server_port);
}
