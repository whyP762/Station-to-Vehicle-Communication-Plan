#ifndef __APP_PROTOCOL_H
#define __APP_PROTOCOL_H

#include <stdbool.h>
#include <stdint.h>
#include "main.h"

/* 初始化协议和 USART2 接收 */
bool AppProtocol_Init(void);

/* 主循环调用：处理接收数据、重启异常后的 DMA、驱动协议状态机 */
void AppProtocol_Poll(void);

/* 发送一帧业务数据，type 不能为 0xFF */
bool AppProtocol_Send(uint8_t type, const uint8_t* data, uint8_t len);

/* 当前 TX 队列为空且没有在等 ACK 的帧 */
bool AppProtocol_IsTxIdle(void);

/* HAL 回调转接，由 main.c 的 HAL 回调调用 */
void AppProtocol_OnRxEvent(UART_HandleTypeDef* huart, uint16_t size);
void AppProtocol_OnError(UART_HandleTypeDef* huart);

#endif // __APP_PROTOCOL_H
