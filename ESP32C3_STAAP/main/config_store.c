#include "config_store.h"
#include <string.h>

/* 临时测试用本站ID，后续由 NVS role/node_id 决定 */
#define CONFIG_STORE_LOCAL_STATION_ID 1U
#define CONFIG_STORE_TEST_VERSION     1U

/* ConfigStore 保存本端运行态；Command_CfgData_t 只在对外转换时临时生成 */
static ConfigStore_t s_store;
static bool s_inited = false;

static void config_store_set_station_route(Command_CfgRoute_t *dst,
                                           Route_ID_t id,
                                           const char *name)
{
    dst->route_id = id;
    strncpy(dst->name, name, sizeof(dst->name) - 1U);
    dst->name[sizeof(dst->name) - 1U] = '\0';
}

void ConfigStore_Init(void)
{
    s_inited = false;
    memset(&s_store, 0, sizeof(s_store));

    /* 临时测试数据：后续替换为从 NVS 读取 role/node_id/config_version/本端视图 */
    s_store.role = CONFIG_ROLE_STATION;
    s_store.node_id = CONFIG_STORE_LOCAL_STATION_ID;
    s_store.config_version = CONFIG_STORE_TEST_VERSION;

    if (s_store.role == CONFIG_ROLE_STATION)
    {
        s_store.local.station.route_count = 2U;
        config_store_set_station_route(&s_store.local.station.routes[0], 1U, "Route 1");
        config_store_set_station_route(&s_store.local.station.routes[1], 2U, "Route 2");
    }

    s_inited = true;
}

bool ConfigStore_IsReady(void)
{
    return s_inited;
}

bool ConfigStore_GetCfgData(Command_CfgData_t *out)
{
    if (!out || !s_inited)
    {
        return false;
    }

    memset(out, 0, sizeof(*out));

    /* 当前站点端只提供 route 摘要；车辆端需要单独的车辆配置命令/流程 */
    if (s_store.role != CONFIG_ROLE_STATION)
    {
        return false;
    }

    const uint8_t route_count = s_store.local.station.route_count;
    if (route_count > CMD_MAX_ROUTES)
    {
        return false;
    }

    out->config_version = s_store.config_version;
    out->role = CMD_NODE_ROLE_STATION;
    out->route_count = route_count;
    memcpy(out->routes, s_store.local.station.routes,
           sizeof(out->routes[0]) * route_count);
    return true;
}
