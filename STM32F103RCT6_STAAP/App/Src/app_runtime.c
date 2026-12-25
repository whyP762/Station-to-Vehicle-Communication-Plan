#include "app_runtime.h"
#include <string.h>

static AppRuntimeConfig_t s_runtime_cfg;
static Command_CountsUpdate_t s_counts;
static Command_NetStatus_t s_net_status;
static uint8_t s_local_waiting[CMD_MAX_ROUTES];

static int app_runtime_find_route(Route_ID_t route_id)
{
    for (uint8_t i = 0U; i < s_runtime_cfg.route_count; i++)
    {
        if (s_runtime_cfg.routes[i].route_id == route_id)
        {
            return (int)i;
        }
    }
    return -1;
}

void AppRuntime_Init(void)
{
    memset(&s_runtime_cfg, 0, sizeof(s_runtime_cfg));
    memset(&s_counts, 0, sizeof(s_counts));
    memset(&s_net_status, 0, sizeof(s_net_status));
    memset(s_local_waiting, 0, sizeof(s_local_waiting));
}

bool AppRuntime_ApplyCfgData(const Command_CfgData_t* cfg)
{
    if (!cfg)
    {
        return false;
    }
    if (cfg->config_version == 0U || cfg->role == 0u)
    {
        LOG_INFO("Role is unknown or config_version is 0. Wait esp32 to resend data");
        s_runtime_cfg.config_version = 0;
        s_runtime_cfg.role = 0;
        s_runtime_cfg.route_count = 0;
        memset(s_runtime_cfg.routes, 0, sizeof(s_runtime_cfg.routes));
        memset(&s_counts, 0, sizeof(s_counts));
        memset(s_local_waiting, 0, sizeof(s_local_waiting));
        return true;
    }

    /* 相同版本且角色一致视为已同步，不重复覆盖运行态 */
    if ((s_runtime_cfg.config_version == cfg->config_version) &&
        (s_runtime_cfg.role == cfg->role))
    {
        return true;
    }

    s_runtime_cfg.config_version = cfg->config_version;
    s_runtime_cfg.role = cfg->role;
    s_runtime_cfg.route_count = cfg->route_count;
    memset(s_runtime_cfg.routes, 0, sizeof(s_runtime_cfg.routes));
    memcpy(s_runtime_cfg.routes, cfg->routes,
           sizeof(s_runtime_cfg.routes[0]) * cfg->route_count);
    memset(&s_counts, 0, sizeof(s_counts));
    memset(s_local_waiting, 0, sizeof(s_local_waiting));
    return true;
}

const AppRuntimeConfig_t* AppRuntime_GetConfig(void)
{
    return &s_runtime_cfg;
}

bool AppRuntime_ApplyCountsUpdate(const Command_CountsUpdate_t* cmd)
{
    if (!cmd)
    {
        return false;
    }

    /* 配置尚未同步或版本不匹配时，人数数据对应的路线表可能已经过期 */
    if ((s_runtime_cfg.role == CMD_NODE_ROLE_UNKNOWN) ||
        (cmd->config_version != s_runtime_cfg.config_version))
    {
        return false;
    }

    s_counts = *cmd;
    return true;
}

const Command_CountsUpdate_t* AppRuntime_GetCounts(void)
{
    return &s_counts;
}

bool AppRuntime_SetLocalWaiting(Route_ID_t route_id, uint8_t waiting)
{
    if (s_runtime_cfg.role != CMD_NODE_ROLE_STATION)
    {
        return false;
    }
    int index = app_runtime_find_route(route_id);
    if (index < 0)
    {
        return false;
    }
    s_local_waiting[(uint8_t)index] = waiting;
    return true;
}

bool AppRuntime_ClearLocalWaiting(Route_ID_t route_id)
{
    if (s_runtime_cfg.role != CMD_NODE_ROLE_STATION)
    {
        return false;
    }
    int index = app_runtime_find_route(route_id);
    if (index < 0)
    {
        return false;
    }
    s_local_waiting[(uint8_t)index] = 0U;
    return true;
}

bool AppRuntime_BuildCountsReport(uint8_t dir, Command_CountsReport_t* out)
{
    if ((out == NULL) || (s_runtime_cfg.role != CMD_NODE_ROLE_STATION))
    {
        return false;
    }

    memset(out, 0, sizeof(*out));
    out->dir = dir;
    out->count = s_runtime_cfg.route_count;
    for (uint8_t i = 0U; i < out->count; i++)
    {
        out->items[i].route_id = s_runtime_cfg.routes[i].route_id;
        out->items[i].waiting = s_local_waiting[i];
    }
    return true;
}

bool AppRuntime_ApplyNetStatus(const Command_NetStatus_t* cmd)
{
    if (!cmd)
    {
        return false;
    }
    s_net_status = *cmd;
    return true;
}

const Command_NetStatus_t* AppRuntime_GetNetStatus(void)
{
    return &s_net_status;
}
