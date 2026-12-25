#include "app_commands.h"
#include "app_runtime.h"
#include "app_protocol.h"
#include "app_config.h"
#include "protocol.h"
#include "Command_define.h"
#include "Command_type.h"
#include "Log.h"

typedef enum
{
    APP_LINK_STATE_DOWN = 0,
    APP_LINK_STATE_UP
} AppLinkState_t;

typedef void (*AppCmdHandlerFn_t)(const CommandParam_t *param);

typedef struct
{
    CommandType_t      type;
    AppCmdHandlerFn_t  handle;
} AppCmdHandlerEntry_t;

static uint32_t s_heartbeat_receive = 0U;
static AppLinkState_t s_link_state = APP_LINK_STATE_DOWN;
static bool s_syn_sent = false;
static uint32_t s_last_syn_tick = 0U;
static uint32_t s_last_heartbeat_tick = 0U;

bool AppCommands_Send(CommandType_t type, const CommandParam_t *param)
{
    uint8_t payload[UART_PROTOCOL_MAX_PAYLOAD_SIZE];
    size_t payload_len = 0U;

    if (!Command_Encode(type, param, payload, sizeof(payload), &payload_len))
    {
        LOG_WARN("Command encode failed: type=0x%02X(%s)",
                 (unsigned)type, Command_GetName((uint8_t)type));
        return false;
    }
    if (!AppProtocol_Send((uint8_t)type, payload, (uint8_t)payload_len))
    {
        LOG_WARN("Command enqueue failed: type=0x%02X(%s)",
                 (unsigned)type, Command_GetName((uint8_t)type));
        return false;
    }
    return true;
}

/* ======================== 命令处理器 ======================== */

static void handle_link_syn_ack(const CommandParam_t *param)
{
    (void)param;
    if (s_link_state != APP_LINK_STATE_UP)
    {
        s_link_state = APP_LINK_STATE_UP;
        s_last_heartbeat_tick = HAL_GetTick();
        LOG_INFO("Link established with ESP32");
        (void)AppCommands_Send(CMD_LINK_ACK, NULL);
        (void)AppCommands_Send(CMD_CFG_GET, NULL);
    }
    else
    {
        (void)AppCommands_Send(CMD_LINK_ACK, NULL);
    }
}

static void handle_link_heartbeat(const CommandParam_t *param)
{
    (void)param;
    if (s_link_state == APP_LINK_STATE_UP)
    {
        s_last_heartbeat_tick = HAL_GetTick();
    }
    LOG_DEBUG("Heartbeat received:%u", ++s_heartbeat_receive);
}

static void handle_cfg_data(const CommandParam_t *param)
{
    const Command_CfgData_t *cfg = &param->cfg_data;

    if (!AppRuntime_ApplyCfgData(cfg))
    {
        LOG_WARN("CFG_DATA apply failed");
        return;
    }
    LOG_DEBUG("Runtime config ver=%lu role=%u routes=%u",
              (unsigned long)cfg->config_version,
              (unsigned)cfg->role, (unsigned)cfg->route_count);
    for (size_t i = 0; i < cfg->route_count; i++)
    {
        LOG_DEBUG("Route %zu: ID=%u, Name=%s",
                  i, (unsigned)cfg->routes[i].route_id, cfg->routes[i].name);
    }
#if APP_CMD_TEST_COUNTS_REPORT
    if (cfg->role == CMD_NODE_ROLE_STATION)
    {
        CommandParam_t report_param = {0};
        if ((cfg->route_count > 0U) &&
            AppRuntime_SetLocalWaiting(cfg->routes[0].route_id, 5U) &&
            AppRuntime_BuildCountsReport(0U,
                                         &report_param.counts_report) &&
            AppCommands_Send(CMD_COUNTS_REPORT, &report_param))
        {
            LOG_INFO("TEST: COUNTS_REPORT enqueued dir=%u count=%u",
                     (unsigned)report_param.counts_report.dir,
                     (unsigned)report_param.counts_report.count);
        }
    }
#endif
}

static void handle_counts_update(const CommandParam_t *param)
{
    if (!AppRuntime_ApplyCountsUpdate(&param->counts_update))
    {
        LOG_WARN("COUNTS_UPDATE apply failed (ver=%lu dir=%u online=%u count=%u)",
                 (unsigned long)param->counts_update.config_version,
                 (unsigned)param->counts_update.dir,
                 (unsigned)param->counts_update.online,
                 (unsigned)param->counts_update.count);
        return;
    }

    const Command_CountsUpdate_t *counts = AppRuntime_GetCounts();
    LOG_DEBUG("Counts update ver=%lu dir=%u online=%u count=%u",
              (unsigned long)counts->config_version,
              (unsigned)counts->dir, (unsigned)counts->online,
              (unsigned)counts->count);
    for (uint8_t i = 0U; i < counts->count; i++)
    {
        LOG_DEBUG("Count[%u]: route=%u waiting=%u", (unsigned)i,
                  (unsigned)counts->items[i].route_id,
                  (unsigned)counts->items[i].waiting);
    }
}

static void handle_clear_forward(const CommandParam_t *param)
{
    const Route_ID_t route_id = param->clear.route_id;

    if (!AppRuntime_ClearLocalWaiting(route_id))
    {
        LOG_WARN("CLEAR_FORWARD route=%u not found or not station",
                 (unsigned)route_id);
        return;
    }
    if (!AppCommands_Send(CMD_CLEAR_DONE, param))
    {
        LOG_WARN("Failed to enqueue CLEAR_DONE route=%u",
                 (unsigned)route_id);
        return;
    }
    LOG_INFO("Clear route=%u done", (unsigned)route_id);
}

static void handle_net_status(const CommandParam_t *param)
{
    if (!AppRuntime_ApplyNetStatus(&param->net_status))
    {
        return;
    }
    const Command_NetStatus_t *net = AppRuntime_GetNetStatus();
    LOG_DEBUG("Net status state=%u station=%u rssi=%d online=%u",
              (unsigned)net->state, (unsigned)net->station_id,
              (int)net->rssi, (unsigned)net->online);
}

static void handle_time_set(const CommandParam_t *param)
{
    const Command_TimeSet_t *t = &param->time_set;
    /* 待接入 DS1302 后在此写 RTC */
    LOG_INFO("TIME_SET %04u-%02u-%02u %02u:%02u:%02u",
             (unsigned)t->year, (unsigned)t->month, (unsigned)t->day,
             (unsigned)t->hour, (unsigned)t->minute, (unsigned)t->second);
}

/* ======================== 命令分派表 ======================== */

static const AppCmdHandlerEntry_t s_handlers[] =
{
    { CMD_LINK_SYN_ACK,   handle_link_syn_ack   },
    { CMD_LINK_HEARTBEAT, handle_link_heartbeat },
    { CMD_CFG_DATA,       handle_cfg_data       },
    { CMD_COUNTS_UPDATE,  handle_counts_update  },
    { CMD_CLEAR_FORWARD,  handle_clear_forward  },
    { CMD_NET_STATUS,     handle_net_status     },
    { CMD_TIME_SET,       handle_time_set       },
};

static const AppCmdHandlerEntry_t *app_command_find_handler(CommandType_t type)
{
    for (size_t i = 0U; i < (sizeof(s_handlers) / sizeof(s_handlers[0])); i++)
    {
        if (s_handlers[i].type == type)
        {
            return &s_handlers[i];
        }
    }
    return NULL;
}

/* ======================== 公共接口 ======================== */

void AppCommands_Init(void)
{
    s_heartbeat_receive = 0U;
    s_link_state = APP_LINK_STATE_DOWN;
    s_syn_sent = false;
    s_last_syn_tick = 0U;
    s_last_heartbeat_tick = 0U;
}

void AppCommands_Poll(void)
{
    const uint32_t now = HAL_GetTick();

    if (s_link_state != APP_LINK_STATE_UP)
    {
        if (!s_syn_sent ||
            ((now - s_last_syn_tick) >= APP_LINK_SYN_INTERVAL_MS))
        {
            if (AppCommands_Send(CMD_LINK_SYN, NULL))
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
        s_link_state = APP_LINK_STATE_DOWN;
        s_syn_sent = false;
    }
}

void AppCommands_OnFrame(uint8_t frame_type, uint8_t frame_seq,
                         const uint8_t* frame_data, uint16_t frame_len)
{
    (void)frame_seq;
    const CommandType_t type = (CommandType_t)frame_type;
    CommandParam_t param;

    if (!Command_Decode(type, frame_data, frame_len, &param))
    {
        LOG_WARN("Command decode failed: type=0x%02X(%s) len=%u",
                 (unsigned)frame_type, Command_GetName(frame_type),
                 (unsigned)frame_len);
        return;
    }

    const AppCmdHandlerEntry_t *entry = app_command_find_handler(type);
    if (!entry)
    {
        LOG_DEBUG("No handler for command: type=0x%02X(%s)",
                  (unsigned)frame_type, Command_GetName(frame_type));
        return;
    }
    entry->handle(&param);
}
