#include "config_store.h"
#include "app_config.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include <string.h>

/* 临时测试用本站ID，后续由 NVS role/node_id 决定 */
#define CONFIG_STORE_LOCAL_STATION_ID 0U
#define CONFIG_STORE_TEST_VERSION     0U

#define CONFIG_STORE_TEST_NODE_ID     1U
#define CONFIG_STORE_TEST_CFG_VERSION 1U

/* ConfigStore 保存本端运行态；Command_CfgData_t 只在对外转换时临时生成 */
static ConfigStore_t s_store;
static Config_Ap_t s_vehicle_ap;
static bool s_inited = false;
static SemaphoreHandle_t s_lock = NULL;

static bool config_store_lock(void)
{
    return (s_lock != NULL) &&
           (xSemaphoreTake(s_lock, portMAX_DELAY) == pdTRUE);
}

static void config_store_unlock(void)
{
    if (s_lock != NULL)
    {
        (void)xSemaphoreGive(s_lock);
    }
}

static void config_store_init_baseinfo(ConfigBaseinfo_t *baseinfo)
{
    memset(baseinfo, 0, sizeof(*baseinfo));
    baseinfo->magic = CONFIG_NVS_MAGIC;
    baseinfo->format_version = CONFIG_NVS_FORMAT_VERSION;
    baseinfo->role = CONFIG_ROLE_UNKNOWN;
    baseinfo->node_id = CONFIG_STORE_LOCAL_STATION_ID;
    baseinfo->config_version = CONFIG_STORE_TEST_VERSION;
}

static bool config_store_baseinfo_valid(const ConfigBaseinfo_t *baseinfo)
{
    if (!baseinfo)
    {
        return false;
    }
    if ((baseinfo->magic != CONFIG_NVS_MAGIC) ||
        (baseinfo->format_version != CONFIG_NVS_FORMAT_VERSION))
    {
        return false;
    }
    if ((baseinfo->role != CONFIG_ROLE_UNKNOWN) &&
        (baseinfo->role != CONFIG_ROLE_STATION) &&
        (baseinfo->role != CONFIG_ROLE_VEHICLE))
    {
        return false;
    }
    return true;
}

static bool config_store_station_config_valid(const Config_Station_t *station);

static void config_store_ap_default(Config_Ap_t *ap, bool vehicle)
{
    memset(ap, 0, sizeof(*ap));
    const char *ssid = vehicle ? APP_WIFI_VEHICLE_AP_SSID
                               : APP_WIFI_AP_SSID;
    const char *password = vehicle ? APP_WIFI_VEHICLE_AP_PASSWORD
                                   : APP_WIFI_AP_PASSWORD;
    const uint8_t channel = vehicle ? (uint8_t)APP_WIFI_VEHICLE_AP_CHANNEL
                                    : (uint8_t)APP_WIFI_AP_CHANNEL;
    strncpy(ap->ssid, ssid, sizeof(ap->ssid) - 1U);
    strncpy(ap->password, password, sizeof(ap->password) - 1U);
    ap->channel = channel;
}

static bool config_store_ap_valid(const Config_Ap_t *ap)
{
    if (!ap)
    {
        return false;
    }
    if ((ap->ssid[0] == '\0') ||
        (memchr(ap->ssid, '\0', sizeof(ap->ssid)) == NULL) ||
        (memchr(ap->password, '\0', sizeof(ap->password)) == NULL))
    {
        return false;
    }
    if ((ap->channel < 1U) || (ap->channel > 13U))
    {
        return false;
    }
    const size_t password_len = strlen(ap->password);
    if ((password_len > 0U) && (password_len < 8U))
    {
        return false;
    }
    return true;
}

static bool config_store_station_list_valid(const Station_List_t *stations)
{
    if (!stations || !stations->isInited ||
        (stations->count > STATION_NODE_MAX_COUNT))
    {
        return false;
    }
    if (stations->count == 0U)
    {
        return (stations->head_index == STATION_NEXT_INDEX_NULL) &&
               (stations->tail_index == STATION_NEXT_INDEX_NULL);
    }

    Station_Index_t cur = stations->head_index;
    size_t steps = 0;
    while ((cur != STATION_NEXT_INDEX_NULL) &&
           (cur < STATION_NODE_MAX_COUNT) &&
           (steps < stations->count))
    {
        const Station_Node_t *station = &stations->node[cur];
        if (!station->isValid || (station->id == STATION_ID_INVALID))
        {
            return false;
        }
        cur = station->next_index;
        steps++;
    }
    if (steps != stations->count)
    {
        return false;
    }
    return (stations->tail_index < STATION_NODE_MAX_COUNT) &&
           stations->node[stations->tail_index].isValid;
}

#if APP_NVS_TEST_STATION_ROLE
static void config_store_set_station_route(Command_CfgRoute_t *dst,
                                           Route_ID_t id,
                                           const char *name)
{
    dst->route_id = id;
    strncpy(dst->name, name, sizeof(dst->name) - 1U);
    dst->name[sizeof(dst->name) - 1U] = '\0';
}
#endif

#if APP_NVS_TEST_VEHICLE_ROLE
static bool config_store_test_add_station(Route_Node_t *route,
                                          Station_Direction_t direction,
                                          Station_ID_t id,
                                          const char *name)
{
    Station_Node_t station;
    memset(&station, 0, sizeof(station));
    station.id = id;
    strncpy(station.name, name, sizeof(station.name) - 1U);
    strncpy(station.AP_name, "AP-test", sizeof(station.AP_name) - 1U);
    strncpy(station.AP_password, "PWD-test", sizeof(station.AP_password) - 1U);
    strncpy(station.IP_address, "10.0.0.1", sizeof(station.IP_address) - 1U);
    return Route_Station_Append(route, direction, &station);
}
#endif

void test_nvs_role(void)
{
    memset(&s_store, 0, sizeof(s_store));

    if (!app_nvs_init())
    {
        ESP_LOGE("config_store", "test_nvs_role: NVS init failed");
        return;
    }

    config_store_init_baseinfo(&s_store.baseinfo);
    s_store.baseinfo.node_id = CONFIG_STORE_TEST_NODE_ID;
    s_store.baseinfo.config_version = CONFIG_STORE_TEST_CFG_VERSION;

#if APP_NVS_TEST_STATION_ROLE
    s_store.baseinfo.role = CONFIG_ROLE_STATION;
    config_store_ap_default(&s_store.local.station.ap, false);
    s_store.local.station.route_count = 2U;
    config_store_set_station_route(&s_store.local.station.routes[0], 1U, "local1");
    config_store_set_station_route(&s_store.local.station.routes[1], 2U, "local2");

    if (app_nvs_set_blob("station", &s_store.local.station,
                         sizeof(Config_Station_t)) != ESP_OK)
    {
        ESP_LOGE("config_store", "test_nvs_role: failed to write station blob");
        return;
    }
#elif APP_NVS_TEST_VEHICLE_ROLE
    s_store.baseinfo.role = CONFIG_ROLE_VEHICLE;
    Route_Node_t *route = &s_store.local.vehicle;
    route->id = 1U;
    route->isValid = true;
    strncpy(route->name, "local route", sizeof(route->name) - 1U);
    if (!Station_List_Init(&route->stations[STATION_DIR_FORWARD]) ||
        !Station_List_Init(&route->stations[STATION_DIR_REVERSE]) ||
        !config_store_test_add_station(route, STATION_DIR_FORWARD,
                                       1U, "localA") ||
        !config_store_test_add_station(route, STATION_DIR_FORWARD,
                                       2U, "localB") ||
        !config_store_test_add_station(route, STATION_DIR_REVERSE,
                                       2U, "localB-rev") ||
        !config_store_test_add_station(route, STATION_DIR_REVERSE,
                                       1U, "localA-rev"))
    {
        ESP_LOGE("config_store", "test_nvs_role: failed to build vehicle route");
        return;
    }

    if (app_nvs_set_blob("vehicle", &s_store.local.vehicle,
                         sizeof(Route_Node_t)) != ESP_OK)
    {
        ESP_LOGE("config_store", "test_nvs_role: failed to write vehicle blob");
        return;
    }
    config_store_ap_default(&s_vehicle_ap, true);
    if (app_nvs_set_blob("vehicle_ap", &s_vehicle_ap,
                         sizeof(Config_Ap_t)) != ESP_OK)
    {
        ESP_LOGE("config_store", "test_nvs_role: failed to write vehicle_ap blob");
        return;
    }
#else
    ESP_LOGW("config_store", "test_nvs_role: no test role enabled");
    return;
#endif

    if (app_nvs_set_blob("config", &s_store.baseinfo,
                         sizeof(ConfigBaseinfo_t)) != ESP_OK)
    {
        ESP_LOGE("config_store", "test_nvs_role: failed to write config blob");
        return;
    }

    ESP_LOGI("config_store", "test_nvs_role: wrote role=%d node_id=%u version=%lu",
             (int)s_store.baseinfo.role,
             (unsigned)s_store.baseinfo.node_id,
             (unsigned long)s_store.baseinfo.config_version);
}

void ConfigStore_Init(void)
{
    s_inited = false;
    memset(&s_store, 0, sizeof(s_store));
    config_store_ap_default(&s_vehicle_ap, true);

    if (s_lock == NULL)
    {
        s_lock = xSemaphoreCreateMutex();
        if (s_lock == NULL)
        {
            ESP_LOGE("config_store", "Failed to create config lock");
            return;
        }
    }

    if (!app_nvs_init())
    {
        ESP_LOGE("config_store", "Failed to initialize NVS");
        return;
    }

    ConfigBaseinfo_t baseinfo;
    memset(&baseinfo, 0, sizeof(baseinfo));
    size_t expected_size = sizeof(baseinfo);
    esp_err_t err = app_nvs_get_blob("config", &baseinfo, &expected_size);

    if (err == ESP_ERR_NVS_NOT_FOUND)
    {
        ESP_LOGI("config_store", "No existing config found in NVS, using default values.");
        config_store_init_baseinfo(&s_store.baseinfo);
        if (app_nvs_set_blob("config", &s_store.baseinfo,
                             sizeof(s_store.baseinfo)) != ESP_OK)
        {
            return;
        }
        s_inited = true;
        return;
    }

    if ((err != ESP_OK) ||
        (expected_size != sizeof(baseinfo)) ||
        !config_store_baseinfo_valid(&baseinfo))
    {
        ESP_LOGW("config_store", "Invalid NVS config (err=%s size=%u magic=0x%04X fmt=%u role=%d), reset to UNKNOWN",
                 esp_err_to_name(err), (unsigned)expected_size,
                 (unsigned)baseinfo.magic, (unsigned)baseinfo.format_version,
                 (int)baseinfo.role);
        config_store_init_baseinfo(&s_store.baseinfo);
        if (app_nvs_set_blob("config", &s_store.baseinfo,
                             sizeof(s_store.baseinfo)) != ESP_OK)
        {
            return;
        }
        s_inited = true;
        return;
    }

    memcpy(&s_store.baseinfo, &baseinfo, sizeof(baseinfo));
    ESP_LOGI("config_store", "Loaded NVS config role=%d node_id=%u version=%lu",
             (int)s_store.baseinfo.role,
             (unsigned)s_store.baseinfo.node_id,
             (unsigned long)s_store.baseinfo.config_version);

    if (s_store.baseinfo.role == CONFIG_ROLE_UNKNOWN)
    {
        s_inited = true;
        return;
    }

    if (s_store.baseinfo.role == CONFIG_ROLE_STATION)
    {
        expected_size = sizeof(Config_Station_t);
        err = app_nvs_get_blob("station", &s_store.local.station, &expected_size);
        if ((err != ESP_OK) ||
            (expected_size != sizeof(Config_Station_t)) ||
            !config_store_station_config_valid(&s_store.local.station))
        {
            ESP_LOGE("config_store", "Invalid station config in NVS (err=%s size=%u count=%u)",
                     esp_err_to_name(err), (unsigned)expected_size,
                     (unsigned)s_store.local.station.route_count);
            memset(&s_store.local.station, 0, sizeof(s_store.local.station));
            return;
        }
    }
    else if (s_store.baseinfo.role == CONFIG_ROLE_VEHICLE)
    {
        expected_size = sizeof(Route_Node_t);
        err = app_nvs_get_blob("vehicle", &s_store.local.vehicle, &expected_size);
        const Route_Node_t *route = &s_store.local.vehicle;
        const Station_List_t *forward =
            &route->stations[STATION_DIR_FORWARD];
        const Station_List_t *reverse =
            &route->stations[STATION_DIR_REVERSE];
        const bool route_valid =
            (err == ESP_OK) &&
            (expected_size == sizeof(Route_Node_t)) &&
            route->isValid &&
            (route->id != ROUTE_ID_INVALID) &&
            config_store_station_list_valid(forward) &&
            config_store_station_list_valid(reverse);
        if (!route_valid)
        {
            ESP_LOGE("config_store", "Invalid vehicle config in NVS (err=%s size=%u valid=%d id=%u fwd=%u rev=%u)",
                     esp_err_to_name(err), (unsigned)expected_size,
                     (int)route->isValid, (unsigned)route->id,
                     (unsigned)forward->count, (unsigned)reverse->count);
            memset(&s_store.local.vehicle, 0, sizeof(s_store.local.vehicle));
            return;
        }

        /* vehicle_ap 是后加的可选 key：缺失/损坏时回退默认车辆 AP */
        Config_Ap_t vehicle_ap;
        expected_size = sizeof(vehicle_ap);
        err = app_nvs_get_blob("vehicle_ap", &vehicle_ap, &expected_size);
        if ((err == ESP_OK) && (expected_size == sizeof(vehicle_ap)) &&
            config_store_ap_valid(&vehicle_ap))
        {
            s_vehicle_ap = vehicle_ap;
        }
        else
        {
            ESP_LOGW("config_store", "No valid vehicle_ap in NVS (err=%s size=%u), using default",
                     esp_err_to_name(err), (unsigned)expected_size);
        }
    }

    s_inited = true;
}

bool ConfigStore_IsReady(void)
{
    if (!config_store_lock())
    {
        return false;
    }
    const bool ready = s_inited;
    config_store_unlock();
    return ready;
}

Config_Role_t ConfigStore_GetRole(void)
{
    if (!config_store_lock())
    {
        return CONFIG_ROLE_UNKNOWN;
    }
    const Config_Role_t role = s_inited ? s_store.baseinfo.role
                                        : CONFIG_ROLE_UNKNOWN;
    config_store_unlock();
    return role;
}

bool ConfigStore_HasStationRoute(Route_ID_t route_id)
{
    if (!config_store_lock())
    {
        return false;
    }
    if (!s_inited || (s_store.baseinfo.role != CONFIG_ROLE_STATION))
    {
        config_store_unlock();
        return false;
    }

    const Config_Station_t *station = &s_store.local.station;
    bool found = false;
    if (station->route_count <= CMD_MAX_ROUTES)
    {
        for (uint8_t i = 0U; i < station->route_count; i++)
        {
            if (station->routes[i].route_id == route_id)
            {
                found = true;
                break;
            }
        }
    }
    config_store_unlock();
    return found;
}

uint16_t ConfigStore_GetNodeId(void)
{
    if (!config_store_lock())
    {
        return 0U;
    }
    const uint16_t node_id = s_inited ? s_store.baseinfo.node_id : 0U;
    config_store_unlock();
    return node_id;
}

uint32_t ConfigStore_GetConfigVersion(void)
{
    if (!config_store_lock())
    {
        return 0U;
    }
    const uint32_t version = s_inited ? s_store.baseinfo.config_version : 0U;
    config_store_unlock();
    return version;
}

bool ConfigStore_GetVehicleRouteId(Route_ID_t *out)
{
    if (!out || !config_store_lock())
    {
        return false;
    }
    if (!s_inited || (s_store.baseinfo.role != CONFIG_ROLE_VEHICLE) ||
        !s_store.local.vehicle.isValid ||
        (s_store.local.vehicle.id == ROUTE_ID_INVALID))
    {
        config_store_unlock();
        return false;
    }
    *out = s_store.local.vehicle.id;
    config_store_unlock();
    return true;
}

bool ConfigStore_GetStationConfig(Config_Station_t *out)
{
    if (!out || !config_store_lock())
    {
        return false;
    }
    if (!s_inited || (s_store.baseinfo.role != CONFIG_ROLE_STATION))
    {
        config_store_unlock();
        return false;
    }
    memcpy(out, &s_store.local.station, sizeof(*out));
    config_store_unlock();
    return true;
}

bool ConfigStore_GetVehicleConfig(Route_Node_t *out)
{
    if (!out || !config_store_lock())
    {
        return false;
    }
    if (!s_inited || (s_store.baseinfo.role != CONFIG_ROLE_VEHICLE))
    {
        config_store_unlock();
        return false;
    }
    memcpy(out, &s_store.local.vehicle, sizeof(*out));
    config_store_unlock();
    return true;
}

bool ConfigStore_GetVehicleAp(Config_Ap_t *out)
{
    if (!out || !config_store_lock())
    {
        return false;
    }
    if (!s_inited || (s_store.baseinfo.role != CONFIG_ROLE_VEHICLE))
    {
        config_store_unlock();
        return false;
    }
    *out = s_vehicle_ap;
    config_store_unlock();
    return true;
}

bool ConfigStore_GetCfgData(Command_CfgData_t *out)
{
    if (!out || !config_store_lock())
    {
        return false;
    }
    if (!s_inited)
    {
        config_store_unlock();
        return false;
    }

    memset(out, 0, sizeof(*out));

    /* 当前站点端只提供 route 摘要；车辆端需要单独的车辆配置命令/流程 */
    if (s_store.baseinfo.role == CONFIG_ROLE_UNKNOWN)
    {
        out->config_version = 0U;
        out->role = CMD_NODE_ROLE_UNKNOWN;
        out->route_count = 0U;
        memset(out->routes, 0, sizeof(out->routes));
        config_store_unlock();
        return true;
    }

    if (s_store.baseinfo.role == CONFIG_ROLE_VEHICLE)
    {
        const Route_Node_t *route = &s_store.local.vehicle;
        if (!route->isValid || (route->id == ROUTE_ID_INVALID))
        {
            config_store_unlock();
            return false;
        }

        /* 车辆端对外只下发自身一条路线摘要，完整站点序列留在本地运行态 */
        out->config_version = s_store.baseinfo.config_version;
        out->role = CMD_NODE_ROLE_VEHICLE;
        out->route_count = 1U;
        out->routes[0].route_id = route->id;
        strncpy(out->routes[0].name, route->name,
                sizeof(out->routes[0].name) - 1U);
        out->routes[0].name[sizeof(out->routes[0].name) - 1U] = '\0';
        config_store_unlock();
        return true;
    }

    if (s_store.baseinfo.role != CONFIG_ROLE_STATION)
    {
        config_store_unlock();
        return false;
    }

    const uint8_t route_count = s_store.local.station.route_count;
    if (route_count > CMD_MAX_ROUTES)
    {
        config_store_unlock();
        return false;
    }

    out->config_version = s_store.baseinfo.config_version;
    out->role = CMD_NODE_ROLE_STATION;
    out->route_count = route_count;
    memcpy(out->routes, s_store.local.station.routes,
           sizeof(out->routes[0]) * route_count);
    config_store_unlock();
    return true;
}

static bool config_store_station_config_valid(const Config_Station_t *station)
{
    if (!station || (station->route_count > CMD_MAX_ROUTES))
    {
        return false;
    }

    if (!config_store_ap_valid(&station->ap))
    {
        return false;
    }

    for (uint8_t i = 0U; i < station->route_count; i++)
    {
        if (station->routes[i].route_id == ROUTE_ID_INVALID)
        {
            return false;
        }
        for (uint8_t j = 0U; j < i; j++)
        {
            if (station->routes[j].route_id == station->routes[i].route_id)
            {
                return false;
            }
        }
    }
    return true;
}

static bool config_store_vehicle_config_valid(const Route_Node_t *route)
{
    if (!route || !route->isValid || (route->id == ROUTE_ID_INVALID))
    {
        return false;
    }
    return config_store_station_list_valid(&route->stations[STATION_DIR_FORWARD]) &&
           config_store_station_list_valid(&route->stations[STATION_DIR_REVERSE]);
}

static bool config_store_commit_baseinfo(Config_Role_t role,
                                         uint16_t node_id,
                                         uint32_t *out_version)
{
    ConfigBaseinfo_t next_base = s_store.baseinfo;
    uint32_t next_version = s_store.baseinfo.config_version + 1U;
    if (next_version == 0U)
    {
        next_version = 1U;
    }

    next_base.magic = CONFIG_NVS_MAGIC;
    next_base.format_version = CONFIG_NVS_FORMAT_VERSION;
    next_base.role = role;
    next_base.node_id = node_id;
    next_base.config_version = next_version;

    if (app_nvs_set_blob("config", &next_base, sizeof(next_base)) != ESP_OK)
    {
        return false;
    }
    s_store.baseinfo = next_base;
    if (out_version)
    {
        *out_version = next_version;
    }
    return true;
}

bool ConfigStore_UpdateStation(const Config_Station_t *station,
                               uint16_t node_id,
                               uint32_t *out_version)
{
    if (!config_store_station_config_valid(station) || !config_store_lock())
    {
        return false;
    }
    if (!s_inited)
    {
        config_store_unlock();
        return false;
    }

    if (app_nvs_set_blob("station", station, sizeof(*station)) != ESP_OK)
    {
        config_store_unlock();
        return false;
    }
    if (!config_store_commit_baseinfo(CONFIG_ROLE_STATION, node_id,
                                      out_version))
    {
        config_store_unlock();
        return false;
    }

    memset(&s_store.local, 0, sizeof(s_store.local));
    memcpy(&s_store.local.station, station, sizeof(*station));
    s_inited = true;
    config_store_unlock();
    return true;
}

bool ConfigStore_UpdateVehicle(const Route_Node_t *route,
                               const Config_Ap_t *ap,
                               uint16_t node_id,
                               uint32_t *out_version)
{
    if (!config_store_vehicle_config_valid(route) ||
        !config_store_ap_valid(ap) || !config_store_lock())
    {
        return false;
    }
    if (!s_inited)
    {
        config_store_unlock();
        return false;
    }

    if (app_nvs_set_blob("vehicle_ap", ap, sizeof(*ap)) != ESP_OK)
    {
        config_store_unlock();
        return false;
    }
    if (app_nvs_set_blob("vehicle", route, sizeof(*route)) != ESP_OK)
    {
        config_store_unlock();
        return false;
    }
    if (!config_store_commit_baseinfo(CONFIG_ROLE_VEHICLE, node_id,
                                      out_version))
    {
        config_store_unlock();
        return false;
    }

    memset(&s_store.local, 0, sizeof(s_store.local));
    memcpy(&s_store.local.vehicle, route, sizeof(*route));
    s_vehicle_ap = *ap;
    s_inited = true;
    config_store_unlock();
    return true;
}
