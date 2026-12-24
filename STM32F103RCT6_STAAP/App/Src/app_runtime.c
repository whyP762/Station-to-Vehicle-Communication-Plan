#include "app_runtime.h"
#include <string.h>

static AppRuntimeConfig_t s_runtime_cfg;

void AppRuntime_Init(void)
{
    memset(&s_runtime_cfg, 0, sizeof(s_runtime_cfg));
}

bool AppRuntime_ApplyCfgData(const uint8_t* payload, uint16_t len)
{
    Command_CfgData_t cfg;
    if (!Command_CfgData_Decode(payload, len, &cfg))
    {
        return false;
    }
    if (cfg.config_version == 0U)
    {
        return false;
    }

    /* 相同版本且角色一致视为已同步，不重复覆盖运行态 */
    if ((s_runtime_cfg.config_version == cfg.config_version) &&
        (s_runtime_cfg.role == cfg.role))
    {
        return true;
    }

    s_runtime_cfg.config_version = cfg.config_version;
    s_runtime_cfg.role = cfg.role;
    s_runtime_cfg.route_count = cfg.route_count;
    memset(s_runtime_cfg.routes, 0, sizeof(s_runtime_cfg.routes));
    memcpy(s_runtime_cfg.routes, cfg.routes,
           sizeof(s_runtime_cfg.routes[0]) * cfg.route_count);
    return true;
}

const AppRuntimeConfig_t* AppRuntime_GetConfig(void)
{
    return &s_runtime_cfg;
}
