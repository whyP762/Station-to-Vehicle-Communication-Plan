#ifndef __APP_RUNTIME_H__
#define __APP_RUNTIME_H__

#include <stdbool.h>
#include <stdint.h>
#include "Command_type.h"

typedef struct AppRuntimeConfig
{
    uint32_t config_version;
    uint8_t  role;          /* CMD_NODE_ROLE_* */
    uint8_t  route_count;
    Command_CfgRoute_t routes[CMD_MAX_ROUTES];
} AppRuntimeConfig_t;

void AppRuntime_Init(void);

/* 解码 CFG_DATA payload 并按 config_version 更新运行态配置 */
bool AppRuntime_ApplyCfgData(const uint8_t* payload, uint16_t len);

const AppRuntimeConfig_t* AppRuntime_GetConfig(void);

#endif // __APP_RUNTIME_H__
