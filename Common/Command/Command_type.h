#ifndef __COMMAND_TYPE_H__
#define __COMMAND_TYPE_H__

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "Command_define.h"
#include "Station_type.h"
#include "Route_type.h"

/*
 * 回调里常用写法（AppProtocol 的 frame_received_handler）：
 *
 * switch (frame_type)
 * {
 * case CMD_COUNTS_UPDATE:
 * {
 *     Command_CountsUpdate_t cmd;
 *     if (!Command_CountsUpdate_Decode(frame_data, frame_len, &cmd))
 *     {
 *         LOG_WARN("bad COUNTS_UPDATE len=%u", frame_len);
 *         break;
 *     }
 *     // 更新界面/人数状态，例如：ui_set_counts(&cmd);
 *     break;
 * }
 * case CMD_LINK_HEARTBEAT:
 *     // 标记 ESP32 在线 / 刷新最近通信时间
 *     break;
 * default:
 *     break;
 * }
 */

/* 命令名（调试/日志用），未知命令返回 "UNKNOWN" */
const char *Command_GetName(uint8_t cmd);

/* ======================== 配置摘要 ======================== */

typedef struct Command_CfgRoute
{
    Route_ID_t route_id;
    char name[ROUTE_NAME_MAX_LEN];
} Command_CfgRoute_t;

typedef struct Command_CfgData
{
    uint32_t config_version;
    uint8_t  role;          /* CMD_NODE_ROLE_* */
    uint8_t  route_count;
    Command_CfgRoute_t routes[CMD_MAX_ROUTES];
} Command_CfgData_t;

/* [config_version:4][role:1][route_count:1]
 * repeat: [route_id:2][name_len:1][name...] */
size_t Command_CfgData_Encode(const Command_CfgData_t *cmd,
                              uint8_t *buffer, size_t buffer_size);
bool Command_CfgData_Decode(const uint8_t *buffer, size_t length,
                            Command_CfgData_t *cmd);

/* ======================== 人数类 ======================== */

typedef struct Command_CountItem
{
    Route_ID_t route_id;
    uint8_t waiting;
} Command_CountItem_t;

typedef struct Command_CountsReport
{
    uint8_t count;
    Command_CountItem_t items[CMD_MAX_ROUTES];
} Command_CountsReport_t;

/* [count:1] repeat: [route_id:2][waiting:1] */
size_t Command_CountsReport_Encode(const Command_CountsReport_t *cmd,
                                   uint8_t *buffer, size_t buffer_size);
bool Command_CountsReport_Decode(const uint8_t *buffer, size_t length,
                                 Command_CountsReport_t *cmd);

typedef struct Command_CountsUpdate
{
    uint32_t config_version;
    uint8_t dir;
    uint8_t online;
    uint8_t count;
    Command_CountItem_t items[CMD_MAX_ROUTES];
} Command_CountsUpdate_t;

/* [config_version:4][dir:1][online:1][count:1]
 * repeat: [route_id:2][waiting:1] */
size_t Command_CountsUpdate_Encode(const Command_CountsUpdate_t *cmd,
                                   uint8_t *buffer, size_t buffer_size);
bool Command_CountsUpdate_Decode(const uint8_t *buffer, size_t length,
                                 Command_CountsUpdate_t *cmd);

typedef struct Command_Clear
{
    Route_ID_t route_id;
} Command_Clear_t;

/* [route_id:2] */
size_t Command_Clear_Encode(const Command_Clear_t *cmd,
                            uint8_t *buffer, size_t buffer_size);
bool Command_Clear_Decode(const uint8_t *buffer, size_t length,
                          Command_Clear_t *cmd);

/* ======================== 网络/状态类 ======================== */

typedef struct Command_NetStatus
{
    uint8_t state;
    Station_ID_t station_id;
    int8_t rssi;
    uint8_t online;
} Command_NetStatus_t;

/* [state:1][station_id:2][rssi:1][online:1] */
size_t Command_NetStatus_Encode(const Command_NetStatus_t *cmd,
                                uint8_t *buffer, size_t buffer_size);
bool Command_NetStatus_Decode(const uint8_t *buffer, size_t length,
                              Command_NetStatus_t *cmd);

/* ======================== 时间类 ======================== */

typedef struct Command_TimeSet
{
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
} Command_TimeSet_t;

/* [year:2][month:1][day:1][hour:1][minute:1][second:1] */
size_t Command_TimeSet_Encode(const Command_TimeSet_t *cmd,
                              uint8_t *buffer, size_t buffer_size);
bool Command_TimeSet_Decode(const uint8_t *buffer, size_t length,
                            Command_TimeSet_t *cmd);

#endif // !__COMMAND_TYPE_H__
