#ifndef __CONFIG_STORE_H__
#define __CONFIG_STORE_H__

#include <stdbool.h>
#include <stdint.h>
#include "Command_type.h"
#include "Station_type.h"
#include "Route_type.h"

typedef enum
{
    CONFIG_ROLE_UNKNOWN = 0,
    CONFIG_ROLE_STATION,
    CONFIG_ROLE_VEHICLE
} Config_Role_t;

/*
 * 本端配置运行态：
 * - 站点端：local.station.route_count + routes[]（route_id + name 摘要）
 * - 车辆端：local.vehicle（一条 Route + 内嵌 StationList）
 * role/node_id/config_version 是两端公共元信息，不放进各分支里重复保存。
 */
typedef struct ConfigStore
{
    Config_Role_t role;
    uint16_t      node_id;
    uint32_t      config_version;

    union
    {
        struct
        {
            uint8_t route_count;
            Command_CfgRoute_t routes[CMD_MAX_ROUTES];
        } station;

        Route_Node_t vehicle;
    } local;
} ConfigStore_t;

/* 初始化配置存储（后续在这里从 NVS 加载） */
void ConfigStore_Init(void);

/* 配置存储是否已初始化完成（握手回复 SYN_ACK 前检查） */
bool ConfigStore_IsReady(void);

/* 把本端站点视图转换为 CFG_DATA 协议 DTO，供 CFG_GET 回复使用 */
bool ConfigStore_GetCfgData(Command_CfgData_t *out);

#endif // !__CONFIG_STORE_H__
