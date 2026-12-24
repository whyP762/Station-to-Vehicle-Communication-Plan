#ifndef __APP_COMMANDS_H
#define __APP_COMMANDS_H

#include <stdint.h>

/* 初始化应用层链路状态 */
void AppCommands_Init(void);

/* 主循环周期调用：握手 SYN 重发、已建立链路的超时检测 */
void AppCommands_Poll(void);

/* 协议层收到的业务帧统一交给应用命令分发处理 */
void AppCommands_OnFrame(uint8_t frame_type, uint8_t frame_seq,
                         const uint8_t* payload, uint16_t len);

#endif // __APP_COMMANDS_H
