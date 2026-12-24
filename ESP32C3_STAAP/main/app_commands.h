#ifndef __APP_COMMANDS_H__
#define __APP_COMMANDS_H__

#include <stdint.h>

/* 应用层链路是否已完成三次握手 */
bool AppCommands_IsLinkReady(void);

/* 协议层收到的业务帧统一交给应用命令分发处理 */
void AppCommands_OnFrame(uint8_t frame_type, uint8_t frame_seq,
                         const uint8_t* payload, uint16_t len);

#endif // __APP_COMMANDS_H__
