#ifndef __APP_RUNTIME_H__
#define __APP_RUNTIME_H__

#include <stdbool.h>
#include <stdint.h>
#include "Command_type.h"
#include "Log.h"

typedef struct AppRuntimeConfig
{
    uint32_t config_version;
    uint8_t  role;          /* CMD_NODE_ROLE_* */
    uint8_t  route_count;
    Command_CfgRoute_t routes[CMD_MAX_ROUTES];
} AppRuntimeConfig_t;

void AppRuntime_Init(void);

/* 按 config_version 更新运行态配置（已由命令层解码） */
bool AppRuntime_ApplyCfgData(const Command_CfgData_t* cfg);

const AppRuntimeConfig_t* AppRuntime_GetConfig(void);

/* 更新最近一次人数状态（已由命令层解码） */
bool AppRuntime_ApplyCountsUpdate(const Command_CountsUpdate_t* cmd);
const Command_CountsUpdate_t* AppRuntime_GetCounts(void);

/* 站点端本地等待人数（按配置中的路线顺序保存，供按键修改/上报使用） */
bool AppRuntime_SetLocalWaiting(Route_ID_t route_id, uint8_t waiting);
bool AppRuntime_ClearLocalWaiting(Route_ID_t route_id);
bool AppRuntime_BuildCountsReport(uint8_t dir, Command_CountsReport_t* out);

/* 保存网络状态（已由命令层解码） */
bool AppRuntime_ApplyNetStatus(const Command_NetStatus_t* cmd);
const Command_NetStatus_t* AppRuntime_GetNetStatus(void);

#endif // __APP_RUNTIME_H__
