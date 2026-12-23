#include "config_store.h"
#include <string.h>

static Command_CfgData_t s_cfg_data;

void ConfigStore_Init(void)
{
    memset(&s_cfg_data, 0, sizeof(s_cfg_data));

    /* 临时内置配置，后续改为从 NVS 加载 */
    s_cfg_data.config_version = 1U;
    s_cfg_data.route_count = 2U;

    s_cfg_data.routes[0].route_id = 1U;
    strncpy(s_cfg_data.routes[0].name, "Route 1",
            sizeof(s_cfg_data.routes[0].name) - 1U);

    s_cfg_data.routes[1].route_id = 2U;
    strncpy(s_cfg_data.routes[1].name, "Route 2",
            sizeof(s_cfg_data.routes[1].name) - 1U);
}

bool ConfigStore_GetCfgData(Command_CfgData_t* out)
{
    if (!out)
    {
        return false;
    }
    memcpy(out, &s_cfg_data, sizeof(*out));
    return true;
}
