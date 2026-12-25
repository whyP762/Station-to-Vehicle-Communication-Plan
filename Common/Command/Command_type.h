#ifndef __COMMAND_TYPE_H__
#define __COMMAND_TYPE_H__

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "Command_define.h"
#include "Station_type.h"
#include "Route_type.h"

/*
 * 统一命令接口：
 *   发送：按命令枚举填好 CommandParam_t 对应成员，再调用 Command_Encode()
 *   接收：调用 Command_Decode()，成功后可读取 CommandParam_t 对应成员
 * 无负载命令（LINK_SYN/LINK_SYN_ACK/LINK_ACK/LINK_HEARTBEAT/CFG_GET）
 * 的 param 可以传 NULL。
 */

/* 命令名（调试/日志用），未知命令返回 "UNKNOWN" */
const char *Command_GetName(uint8_t cmd);

/* ======================== 载荷结构体 ======================== */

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

/* ======================== 人数类 ======================== */

typedef struct Command_CountItem
{
    Route_ID_t route_id;
    uint8_t waiting;
} Command_CountItem_t;

typedef struct Command_CountsReport
{
    uint8_t dir;
    uint8_t count;
    Command_CountItem_t items[CMD_MAX_ROUTES];
} Command_CountsReport_t;

/* [dir:1][count:1] repeat: [route_id:2][waiting:1] */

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

typedef struct Command_Clear
{
    Route_ID_t route_id;
} Command_Clear_t;

/* [route_id:2]，CLEAR_REQ / CLEAR_FORWARD / CLEAR_DONE 共用 */

/* ======================== 网络/状态类 ======================== */

typedef struct Command_NetStatus
{
    uint8_t state;
    Station_ID_t station_id;
    int8_t rssi;
    uint8_t online;
} Command_NetStatus_t;

/* [state:1][station_id:2][rssi:1][online:1] */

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

/* ======================== 统一参数联合体 ======================== */

typedef union CommandParam
{
    Command_CfgData_t      cfg_data;
    Command_CountsReport_t counts_report;
    Command_CountsUpdate_t counts_update;
    Command_Clear_t        clear;
    Command_NetStatus_t    net_status;
    Command_TimeSet_t      time_set;
} CommandParam_t;

/* ======================== 统一编解码接口 ======================== */

/*
 * 按 type 选择 codec 编码 param。
 * - 成功返回 true，实际 payload 长度写入 out_len（无负载命令为 0）
 * - param、buffer、out_len 为空或 type 不支持时返回 false
 */
bool Command_Encode(CommandType_t type, const CommandParam_t *param,
                    uint8_t *buffer, size_t buffer_size, size_t *out_len);

/*
 * 按 type 选择 codec 解码 payload 到 param（先整体清零再填充对应成员）。
 * - 成功返回 true
 * - type 不支持、长度不符或内容非法时返回 false
 */
bool Command_Decode(CommandType_t type, const uint8_t *buffer, size_t length,
                    CommandParam_t *param);

#endif // !__COMMAND_TYPE_H__
