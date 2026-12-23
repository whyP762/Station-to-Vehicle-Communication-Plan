#include "app_commands.h"
#include "app_runtime.h"
#include "Command_define.h"
#include "Command_type.h"
#include "Log.h"

static uint8_t s_heartbeat_receive = 0U;

void AppCommands_OnFrame(uint8_t frame_type, uint8_t frame_seq,
                         const uint8_t* frame_data, uint16_t frame_len)
{
    (void)frame_seq;
    switch (frame_type)
    {
    case CMD_LINK_HEARTBEAT:
        LOG_DEBUG("Heartbeat received:%u", ++s_heartbeat_receive);
        break;
    case CMD_CFG_DATA:
    {
        LOG_DEBUG("CFG_DATA received, len=%u", frame_len);
        if (!AppRuntime_ApplyCfgData(frame_data, frame_len))
        {
            LOG_WARN("CFG_DATA decode/apply failed, len=%u", frame_len);
            break;
        }
        const AppRuntimeConfig_t *cfg = AppRuntime_GetConfig();
        LOG_DEBUG("Runtime config ver=%lu routes=%u",
                  (unsigned long)cfg->config_version, cfg->route_count);
        for (size_t i = 0; i < cfg->route_count; i++)
        {
            LOG_DEBUG("Route %zu: ID=%u, Name=%s",
                      i, (unsigned)cfg->routes[i].route_id, cfg->routes[i].name);
        }
        break;
    }
    default:
        break;
    }
}
