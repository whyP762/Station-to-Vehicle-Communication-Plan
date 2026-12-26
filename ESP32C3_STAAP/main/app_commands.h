#ifndef __APP_COMMANDS_H__
#define __APP_COMMANDS_H__

#include <stdbool.h>
#include <stdint.h>
#include "Command_type.h"

/* 应用层链路是否已完成三次握手 */
bool AppCommands_IsLinkReady(void);

/* 统一命令发送：按 type 选择 codec，填充 param 对应成员 */
bool AppCommands_Send(CommandType_t type, const CommandParam_t *param);

/* 读取站点端最近一次 COUNTS_REPORT 缓存的候车人数（供 UDP 广播使用） */
bool AppCommands_GetStationCounts(Command_CountsReport_t *out);

/* 人数缓存自上次读取后是否变化过；读取后清除标志，用于立即触发广播 */
bool AppCommands_TakeStationCountsChanged(void);

/* 协议层收到的业务帧统一交给应用命令分发处理 */
void AppCommands_OnFrame(uint8_t frame_type, uint8_t frame_seq,
                         const uint8_t* payload, uint16_t len);

#endif // __APP_COMMANDS_H__
