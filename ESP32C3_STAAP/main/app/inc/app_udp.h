#ifndef __APP_UDP_H__
#define __APP_UDP_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "Command_type.h"

/*
 * UDP 网络包格式（与 UART protocol v2 独立，不用 A5 5A 帧格式）：
 *   [magic0:1=0x42][magic1:1=0x53][proto_ver:1][type:1]
 *   [seq:2 LE][station_id:2 LE][payload...]
 *
 * payload 直接复用 Command_Encode/Decode 的二进制布局，
 * type 与 CommandType_t 的对应关系见 app_udp.c 的 codec 表。
 */
#define APP_UDP_MAGIC0          0x42U
#define APP_UDP_MAGIC1          0x53U
#define APP_UDP_HEADER_LEN      8U
#define APP_UDP_MAX_PAYLOAD     128U
#define APP_UDP_MAX_DATAGRAM    (APP_UDP_HEADER_LEN + APP_UDP_MAX_PAYLOAD)

/* UDP 网络包类型（不等于 UART 命令 ID，避免两套协议枚举混用） */
typedef enum
{
    APP_UDP_TYPE_COUNTS_UPDATE = 1,
    APP_UDP_TYPE_CLEAR_REQ,
    APP_UDP_TYPE_CLEAR_DONE
} AppUdpType_t;

typedef struct AppUdpPacket
{
    AppUdpType_t   type;
    uint16_t       seq;
    uint16_t       station_id;
    CommandParam_t param;
} AppUdpPacket_t;

/* 纯编解码：不碰 socket，方便主机端单元测试 */
bool app_udp_encode(AppUdpType_t type, uint16_t seq, uint16_t station_id,
                    const CommandParam_t *param,
                    uint8_t *buffer, size_t buffer_size, size_t *out_len);

bool app_udp_decode(const uint8_t *buffer, size_t length,
                    AppUdpPacket_t *out);

/* 初始化 UDP socket（绑定 8888，非阻塞，允许广播）和收发队列 */
bool app_udp_init(void);

/*
 * 主循环轮询：
 * - 从发送队列取出业务包编码并 sendto
 * - 从 socket 收包解码后放入接收队列
 * 不直接依赖 app_commands 业务层
 */
void app_udp_poll(void);

/* 非阻塞投递一个待发送 UDP 业务包（由桥接层/主循环调用） */
bool app_udp_post_tx(AppUdpType_t type, const CommandParam_t *param);

/* 非阻塞取出一个已解析的 UDP 接收包，无包返回 false */
bool app_udp_take_rx(AppUdpPacket_t *out);

#endif // !__APP_UDP_H__
