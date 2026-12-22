#ifndef __PROTOCOL_PORT_H__
#define __PROTOCOL_PORT_H__

#include <stdbool.h>
#include <stdint.h>

/* 初始化 UART1 和 protocol 实例 */
bool protocol_port_init(void);

/* 轮询串口事件并驱动协议状态机，timeout_ms 为无数据时的等待时间 */
void protocol_port_poll(uint32_t timeout_ms);

/* 发送一帧业务数据，type 不能为 0xFF */
bool protocol_port_send(uint8_t type, const uint8_t* payload, uint8_t len);

#endif // __PROTOCOL_PORT_H__
