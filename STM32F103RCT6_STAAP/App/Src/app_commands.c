#include "app_commands.h"
#include "app_runtime.h"
#include "app_protocol.h"
#include "app_config.h"
#include "Command_define.h"
#include "Command_type.h"
#include "Log.h"

static uint32_t s_heartbeat_receive = 0U;
static bool s_link_established = false;
static bool s_syn_sent = false;
static uint32_t s_last_syn_tick = 0U;
static uint32_t s_last_heartbeat_tick = 0U;

void AppCommands_Init(void)
{
    s_heartbeat_receive = 0U;
    s_link_established = false;
    s_syn_sent = false;
    s_last_syn_tick = 0U;
    s_last_heartbeat_tick = 0U;
}

void AppCommands_Poll(void)
{
    const uint32_t now = HAL_GetTick();

    if (!s_link_established)
    {
        if (!s_syn_sent ||
            ((now - s_last_syn_tick) >= APP_LINK_SYN_INTERVAL_MS))
        {
            if (AppProtocol_Send(CMD_LINK_SYN, NULL, 0))
            {
                s_syn_sent = true;
                s_last_syn_tick = now;
            }
        }
        return;
    }

    if ((now - s_last_heartbeat_tick) >= APP_LINK_HEARTBEAT_TIMEOUT_MS)
    {
        LOG_WARN("ESP32 heartbeat timeout, reset handshake");
        s_link_established = false;
        s_syn_sent = false;
    }
}

void AppCommands_OnFrame(uint8_t frame_type, uint8_t frame_seq,
                         const uint8_t* frame_data, uint16_t frame_len)
{
    (void)frame_seq;
    switch (frame_type)
    {
    case CMD_LINK_SYN_ACK:
    {
        if (!s_link_established)
        {
            s_link_established = true;
            s_last_heartbeat_tick = HAL_GetTick();
            LOG_INFO("Link established with ESP32");
            (void)AppProtocol_Send(CMD_LINK_ACK, NULL, 0);
            (void)AppProtocol_Send(CMD_CFG_GET, NULL, 0);
        }
        else
        {
            (void)AppProtocol_Send(CMD_LINK_ACK, NULL, 0);
        }
        break;
    }
    case CMD_LINK_HEARTBEAT:
        if (s_link_established)
        {
            s_last_heartbeat_tick = HAL_GetTick();
        }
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
        LOG_DEBUG("Runtime config ver=%lu role=%u routes=%u",
                  (unsigned long)cfg->config_version,
                  (unsigned)cfg->role, cfg->route_count);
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
