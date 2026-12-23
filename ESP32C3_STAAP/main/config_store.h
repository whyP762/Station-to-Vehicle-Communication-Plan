#ifndef __CONFIG_STORE_H__
#define __CONFIG_STORE_H__

#include <stdbool.h>
#include <stdint.h>
#include "Command_type.h"

/* 初始化配置存储（后续在这里从 NVS 加载） */
void ConfigStore_Init(void);

/* 获取当前路线摘要配置，供 CFG_GET 回复使用 */
bool ConfigStore_GetCfgData(Command_CfgData_t* out);

#endif // __CONFIG_STORE_H__
