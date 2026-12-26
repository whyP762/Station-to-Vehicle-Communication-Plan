#ifndef __APP_CONFIG_H__
#define __APP_CONFIG_H__

#include "driver/gpio.h"
#include "driver/uart.h"

/* 合宙 ESP32C3-CORE 板载 LED：D4=GPIO12，D5=GPIO13，高电平点亮 */
#define BOARD_LED_D4_PIN GPIO_NUM_12
#define BOARD_LED_D5_PIN GPIO_NUM_13

/*
 * UART1 接 STM32 协议口（UART0 留给 CH343 日志/烧录）
 * 接线：ESP32 TX(GPIO4) -> STM32 PA3(RX)，ESP32 RX(GPIO5) <- STM32 PA2(TX)，共地
 */
#define PROTOCOL_UART_PORT             UART_NUM_1
#define PROTOCOL_UART_TX_PIN           GPIO_NUM_4
#define PROTOCOL_UART_RX_PIN           GPIO_NUM_5
#define PROTOCOL_UART_BAUD_RATE        115200
#define PROTOCOL_UART_RX_BUFFER_SIZE   1024
#define PROTOCOL_UART_TX_BUFFER_SIZE   0
#define PROTOCOL_UART_EVENT_QUEUE_SIZE 16

/* 协议参数 */
#define PROTOCOL_FRAME_HEADER1     0xA5U
#define PROTOCOL_FRAME_HEADER2     0x5AU
#define PROTOCOL_FRAME_TAIL1       0xC3U
#define PROTOCOL_FRAME_TAIL2       0x3CU
#define PROTOCOL_RX_CHUNK_SIZE     32U
#define PROTOCOL_POLL_INTERVAL_MS  10U
#define PROTOCOL_PARSE_TIMEOUT_MS  200U
#define PROTOCOL_TX_QUEUE_CAPACITY 8U

/* 应用参数 */
#define LED_BLINK_INTERVAL_MS      500U

/* SoftAP 默认参数（站点/车辆配置尚未写入 NVS 时使用；正式配置从 ConfigStore 读取） */
#define APP_WIFI_AP_SSID              "AP-test"
#define APP_WIFI_AP_PASSWORD          "PWD-test"
#define APP_WIFI_AP_CHANNEL           1U
#define APP_WIFI_AP_MAX_CONNECTION    8U

/* 车辆本地 AP 默认参数：与站点 AP 使用独立网段 192.168.5.1/24 */
#define APP_WIFI_VEHICLE_AP_SSID      "Vehicle-AP"
#define APP_WIFI_VEHICLE_AP_PASSWORD  "PWD-test"
#define APP_WIFI_VEHICLE_AP_CHANNEL   1U

/* UDP 连接层参数：站点在自身 AP 子网内广播人数 */
#define APP_UDP_PORT                   8888U
#define APP_UDP_BROADCAST_ADDR         "192.168.4.255"
#define APP_UDP_BROADCAST_INTERVAL_MS  1000U
#define APP_UDP_PROTO_VER              1U

/* 调试配置接口访问令牌：Header: Authorization: Bearer <token> */
#define APP_DEBUG_TOKEN               "debug-123456"

/* /debug 保存成功后延迟多久自动复位（给 HTTP 响应留发送时间） */
#define APP_HTTP_RESTART_DELAY_MS     3000U


/* 命令参数*/
#define CMD_HEARTBEAT_INTERVAL_MS 1000U

/* 命令联调开关：车辆角色链路建立后立即下发一次测试人数 */
#define APP_CMD_TEST_COUNTS_UPDATE 0U

/* 路线参数 */
#define ROUTE_DATA_MAX_COUNT      32U

#endif // __APP_CONFIG_H__
