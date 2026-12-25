#ifndef __APP_CONFIG_H
#define __APP_CONFIG_H

#include "main.h"
#include "usart.h"

/* 板载 LED */
#define APP_LED_GPIO_PORT           BORAD_LED_GPIO_Port
#define APP_LED_PIN                 BORAD_LED_Pin
#define APP_LED_INTERVAL_MS         500U

/* USART1 PA9/PA10 -> CH340，日志输出 */
#define APP_LOG_UART_HANDLE         huart1

/* USART2 PA2/PA3 -> ESP32 UART1，协议通信 */
#define APP_PROTOCOL_UART_HANDLE    huart2
#define APP_PROTOCOL_UART_INSTANCE  USART2
#define APP_PROTOCOL_RX_BUFFER_SIZE 64U
#define APP_PROTOCOL_PARSE_TIMEOUT_MS 200U
#define APP_PROTOCOL_TX_QUEUE_DEPTH 4U

/* 链路握手参数 */
#define APP_LINK_SYN_INTERVAL_MS      500U
#define APP_LINK_HEARTBEAT_TIMEOUT_MS 3000U

/* 命令联调开关：站点角色收到 CFG_DATA 后立即上报一次测试人数 */
#define APP_CMD_TEST_COUNTS_REPORT    0U

/* 帧头帧尾，必须和 ESP32 端配置一致 */
#define APP_PROTOCOL_FRAME_HEADER1  0xA5U
#define APP_PROTOCOL_FRAME_HEADER2  0x5AU
#define APP_PROTOCOL_FRAME_TAIL1    0xC3U
#define APP_PROTOCOL_FRAME_TAIL2    0x3CU

#endif // __APP_CONFIG_H
