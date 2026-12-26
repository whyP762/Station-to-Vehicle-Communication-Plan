#include "app_commands.h"
#include "app_config.h"
#include "protocol.h"
#include "protocol_port.h"
#include "config_store.h"
#include "Command_type.h"
#include "esp_log.h"
#include <string.h>

typedef void (*AppCmdHandlerFn_t)(const CommandParam_t *param);

typedef struct
{
    CommandType_t     type;
    AppCmdHandlerFn_t handle;
} AppCmdHandlerEntry_t;

static const char *TAG = "cmd";
static bool s_link_established = false;

/* 站点端最近一次收到的人数快照 */
static Command_CountItem_t s_station_counts[CMD_MAX_ROUTES];
static uint8_t s_station_counts_count = 0U;
static uint8_t s_station_counts_dir = 0U;
static volatile bool s_station_counts_changed = false;

/* ======================== 人数缓存 ======================== */

static bool app_counts_apply_report(const Command_CountsReport_t *report)
{
    if (ConfigStore_GetRole() != CONFIG_ROLE_STATION)
    {
        ESP_LOGW(TAG, "COUNTS_REPORT ignored: local role is not station");
        return false;
    }
    if (report->count > CMD_MAX_ROUTES)
    {
        ESP_LOGW(TAG, "COUNTS_REPORT invalid count=%u", (unsigned)report->count);
        return false;
    }

    /* 先整体校验，确认无误后再替换缓存，避免半更新 */
    for (uint8_t i = 0U; i < report->count; i++)
    {
        if (!ConfigStore_HasStationRoute(report->items[i].route_id))
        {
            ESP_LOGW(TAG, "COUNTS_REPORT unknown route_id=%u",
                     (unsigned)report->items[i].route_id);
            return false;
        }
        for (uint8_t j = 0U; j < i; j++)
        {
            if (report->items[j].route_id == report->items[i].route_id)
            {
                ESP_LOGW(TAG, "COUNTS_REPORT duplicate route_id=%u",
                         (unsigned)report->items[i].route_id);
                return false;
            }
        }
    }

    memset(s_station_counts, 0, sizeof(s_station_counts));
    memcpy(s_station_counts, report->items,
           sizeof(report->items[0]) * report->count);
    s_station_counts_count = report->count;
    s_station_counts_dir = report->dir;
    s_station_counts_changed = true;
    return true;
}

static bool app_counts_clear_route(Route_ID_t route_id)
{
    for (uint8_t i = 0U; i < s_station_counts_count; i++)
    {
        if (s_station_counts[i].route_id == route_id)
        {
            s_station_counts[i].waiting = 0U;
            s_station_counts_changed = true;
            return true;
        }
    }
    return false;
}

/* ======================== 统一发送 ======================== */

bool AppCommands_Send(CommandType_t type, const CommandParam_t *param)
{
    uint8_t payload[UART_PROTOCOL_MAX_PAYLOAD_SIZE];
    size_t payload_len = 0U;

    if (!Command_Encode(type, param, payload, sizeof(payload), &payload_len))
    {
        ESP_LOGW(TAG, "Command encode failed: type=0x%02X(%s)",
                 (unsigned)type, Command_GetName((uint8_t)type));
        return false;
    }
    if (!protocol_port_send((uint8_t)type, payload, (uint8_t)payload_len))
    {
        ESP_LOGW(TAG, "Command enqueue failed: type=0x%02X(%s)",
                 (unsigned)type, Command_GetName((uint8_t)type));
        return false;
    }
    ESP_LOGD(TAG, "TX %s len=%u", Command_GetName((uint8_t)type),
             (unsigned)payload_len);
    return true;
}

/* ======================== 命令处理器 ======================== */

static void handle_link_syn(const CommandParam_t *param)
{
    (void)param;
    if (!ConfigStore_IsReady())
    {
        ESP_LOGW(TAG, "LINK_SYN received before config ready");
        return;
    }
    s_link_established = false;
    ESP_LOGI(TAG, "LINK_SYN -> LINK_SYN_ACK");
    if (!AppCommands_Send(CMD_LINK_SYN_ACK, NULL))
    {
        ESP_LOGW(TAG, "Failed to enqueue LINK_SYN_ACK");
    }
}

static void handle_link_ack(const CommandParam_t *param)
{
    (void)param;
    if (!s_link_established)
    {
        s_link_established = true;
        ESP_LOGI(TAG, "Link established");
    }
}

static void handle_cfg_get(const CommandParam_t *param)
{
    (void)param;
    if (!s_link_established)
    {
        ESP_LOGW(TAG, "CFG_GET received before link established");
        return;
    }
    ESP_LOGI(TAG, "Received CFG_GET command");

    CommandParam_t response = {0};
    if (!ConfigStore_GetCfgData(&response.cfg_data))
    {
        ESP_LOGW(TAG, "Failed to get config data");
        return;
    }
    if (!AppCommands_Send(CMD_CFG_DATA, &response))
    {
        ESP_LOGW(TAG, "Failed to enqueue CFG_DATA response");
    }
}

static void handle_cfg_data(const CommandParam_t *param)
{
    const Command_CfgData_t *cfg = &param->cfg_data;
    ESP_LOGD(TAG, "CFG_DATA ver=%lu role=%u route_count=%u",
             (unsigned long)cfg->config_version,
             (unsigned)cfg->role, cfg->route_count);
    for (uint8_t i = 0; i < cfg->route_count; i++)
    {
        ESP_LOGD(TAG, "  route[%u] id=%u name=%s",
                 i, (unsigned)cfg->routes[i].route_id, cfg->routes[i].name);
    }
}

static void handle_counts_report(const CommandParam_t *param)
{
    if (!s_link_established)
    {
        ESP_LOGW(TAG, "COUNTS_REPORT received before link established");
        return;
    }
    const Command_CountsReport_t *report = &param->counts_report;
    if (!app_counts_apply_report(report))
    {
        return;
    }
    ESP_LOGI(TAG, "COUNTS_REPORT dir=%u count=%u",
             (unsigned)report->dir, (unsigned)report->count);
    for (uint8_t i = 0U; i < report->count; i++)
    {
        ESP_LOGI(TAG, "  count[%u] route=%u waiting=%u",
                 (unsigned)i, (unsigned)report->items[i].route_id,
                 (unsigned)report->items[i].waiting);
    }
}

static void handle_clear_done(const CommandParam_t *param)
{
    const Route_ID_t route_id = param->clear.route_id;
    if (ConfigStore_GetRole() != CONFIG_ROLE_STATION)
    {
        ESP_LOGW(TAG, "CLEAR_DONE ignored: local role is not station");
        return;
    }
    if (!app_counts_clear_route(route_id))
    {
        ESP_LOGW(TAG, "CLEAR_DONE route=%u not in counts cache",
                 (unsigned)route_id);
        return;
    }
    ESP_LOGI(TAG, "CLEAR_DONE route=%u applied", (unsigned)route_id);
}

static void handle_clear_req(const CommandParam_t *param)
{
    /* 后续接入 WiFi/UDP 后转发到站点 ESP32 */
    ESP_LOGI(TAG, "CLEAR_REQ route=%u received (network forward pending)",
             (unsigned)param->clear.route_id);
}

/* ======================== 命令分派表 ======================== */

static const AppCmdHandlerEntry_t s_handlers[] =
{
    { CMD_LINK_SYN,      handle_link_syn      },
    { CMD_LINK_ACK,      handle_link_ack      },
    { CMD_CFG_GET,       handle_cfg_get       },
    { CMD_CFG_DATA,      handle_cfg_data      },
    { CMD_COUNTS_REPORT, handle_counts_report },
    { CMD_CLEAR_REQ,     handle_clear_req     },
    { CMD_CLEAR_DONE,    handle_clear_done    },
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

bool AppCommands_IsLinkReady(void)
{
    return s_link_established;
}

bool AppCommands_GetStationCounts(Command_CountsReport_t *out)
{
    if (!out)
    {
        return false;
    }
    memset(out, 0, sizeof(*out));
    out->dir = s_station_counts_dir;
    out->count = s_station_counts_count;
    memcpy(out->items, s_station_counts,
           sizeof(s_station_counts[0]) * s_station_counts_count);
    return true;
}

bool AppCommands_TakeStationCountsChanged(void)
{
    const bool changed = s_station_counts_changed;
    s_station_counts_changed = false;
    return changed;
}

void AppCommands_OnFrame(uint8_t frame_type, uint8_t frame_seq,
                         const uint8_t* payload, uint16_t len)
{
    ESP_LOGD(TAG, "RX frame type=0x%02X(%s) seq=%u len=%u",
             frame_type, Command_GetName(frame_type),
             frame_seq, (unsigned)len);
    if ((payload != NULL) && (len > 0U))
    {
        ESP_LOG_BUFFER_HEX(TAG, payload, len);
    }

    const CommandType_t type = (CommandType_t)frame_type;
    CommandParam_t param;
    if (!Command_Decode(type, payload, len, &param))
    {
        ESP_LOGW(TAG, "Command decode failed: type=0x%02X(%s) len=%u",
                 frame_type, Command_GetName(frame_type), (unsigned)len);
        return;
    }

    const AppCmdHandlerEntry_t *entry = app_command_find_handler(type);
    if (!entry)
    {
        ESP_LOGD(TAG, "No handler for command: type=0x%02X(%s)",
                 frame_type, Command_GetName(frame_type));
        return;
    }
    entry->handle(&param);
}
