#include "app_udp.h"
#include "app_config.h"
#include "config_store.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static const char *TAG = "app_udp";

/* ======================== 网络包编解码 ======================== */

typedef struct
{
    AppUdpType_t  type;
    CommandType_t command;
} AppUdpCodecEntry_t;

static const AppUdpCodecEntry_t s_codecs[] =
{
    { APP_UDP_TYPE_COUNTS_UPDATE, CMD_COUNTS_UPDATE },
    { APP_UDP_TYPE_CLEAR_REQ,     CMD_CLEAR_REQ     },
    { APP_UDP_TYPE_CLEAR_DONE,    CMD_CLEAR_DONE    },
};

static const AppUdpCodecEntry_t *app_udp_find_codec(AppUdpType_t type)
{
    for (size_t i = 0U; i < (sizeof(s_codecs) / sizeof(s_codecs[0])); i++)
    {
        if (s_codecs[i].type == type)
        {
            return &s_codecs[i];
        }
    }
    return NULL;
}

static const char *app_udp_type_name(AppUdpType_t type)
{
    switch (type)
    {
    case APP_UDP_TYPE_COUNTS_UPDATE:
        return "COUNTS_UPDATE";
    case APP_UDP_TYPE_CLEAR_REQ:
        return "CLEAR_REQ";
    case APP_UDP_TYPE_CLEAR_DONE:
        return "CLEAR_DONE";
    default:
        return "UNKNOWN";
    }
}

static void app_udp_put_u16_le(uint8_t *dst, uint16_t value)
{
    dst[0] = (uint8_t)(value & 0xFFU);
    dst[1] = (uint8_t)((value >> 8) & 0xFFU);
}

static uint16_t app_udp_get_u16_le(const uint8_t *src)
{
    return (uint16_t)((uint16_t)src[0] | ((uint16_t)src[1] << 8));
}

bool app_udp_encode(AppUdpType_t type, uint16_t seq, uint16_t station_id,
                    const CommandParam_t *param,
                    uint8_t *buffer, size_t buffer_size, size_t *out_len)
{
    if (!buffer || !out_len || (buffer_size < APP_UDP_HEADER_LEN))
    {
        return false;
    }

    const AppUdpCodecEntry_t *codec = app_udp_find_codec(type);
    if (!codec)
    {
        return false;
    }

    size_t payload_len = 0U;
    if (!Command_Encode(codec->command, param,
                        buffer + APP_UDP_HEADER_LEN,
                        buffer_size - APP_UDP_HEADER_LEN,
                        &payload_len))
    {
        return false;
    }

    buffer[0] = APP_UDP_MAGIC0;
    buffer[1] = APP_UDP_MAGIC1;
    buffer[2] = (uint8_t)APP_UDP_PROTO_VER;
    buffer[3] = (uint8_t)type;
    app_udp_put_u16_le(&buffer[4], seq);
    app_udp_put_u16_le(&buffer[6], station_id);
    *out_len = APP_UDP_HEADER_LEN + payload_len;
    return true;
}

bool app_udp_decode(const uint8_t *buffer, size_t length,
                    AppUdpPacket_t *out)
{
    if (!buffer || !out || (length < APP_UDP_HEADER_LEN))
    {
        return false;
    }
    if ((buffer[0] != APP_UDP_MAGIC0) || (buffer[1] != APP_UDP_MAGIC1))
    {
        return false;
    }
    if (buffer[2] != APP_UDP_PROTO_VER)
    {
        return false;
    }

    const AppUdpType_t type = (AppUdpType_t)buffer[3];
    const AppUdpCodecEntry_t *codec = app_udp_find_codec(type);
    if (!codec)
    {
        return false;
    }

    const size_t payload_len = length - APP_UDP_HEADER_LEN;
    if (payload_len > APP_UDP_MAX_PAYLOAD)
    {
        return false;
    }

    CommandParam_t param;
    if (!Command_Decode(codec->command, buffer + APP_UDP_HEADER_LEN,
                        payload_len, &param))
    {
        return false;
    }

    memset(out, 0, sizeof(*out));
    out->type = type;
    out->seq = app_udp_get_u16_le(&buffer[4]);
    out->station_id = app_udp_get_u16_le(&buffer[6]);
    out->param = param;
    return true;
}

/* ======================== 队列与 socket 运行态 ======================== */

typedef struct
{
    AppUdpType_t   type;
    CommandParam_t param;
} AppUdpTxItem_t;

static int s_sock = -1;
static QueueHandle_t s_tx_queue = NULL;
static QueueHandle_t s_rx_queue = NULL;
static uint16_t s_tx_seq = 0U;
static bool s_last_send_failed = false;
static bool s_rx_full_logged = false;

/* 主循环单线程调用，静态缓冲避免占用 main task 栈 */
static uint8_t s_rx_buf[APP_UDP_MAX_DATAGRAM];
static AppUdpPacket_t s_rx_pkt;
static uint8_t s_tx_buf[APP_UDP_MAX_DATAGRAM];
static AppUdpTxItem_t s_tx_item;

/* 单次 poll 最多处理数量，防止队列/收包洪泛拖住主循环 */
#define APP_UDP_MAX_TX_PER_POLL 4U
#define APP_UDP_MAX_RX_PER_POLL 8U
#define APP_UDP_TX_QUEUE_LEN    4U
#define APP_UDP_RX_QUEUE_LEN    4U

bool app_udp_init(void)
{
    if (s_sock >= 0)
    {
        return true;
    }

    s_tx_queue = xQueueCreate(APP_UDP_TX_QUEUE_LEN, sizeof(AppUdpTxItem_t));
    s_rx_queue = xQueueCreate(APP_UDP_RX_QUEUE_LEN, sizeof(AppUdpPacket_t));
    if (!s_tx_queue || !s_rx_queue)
    {
        ESP_LOGE(TAG, "create UDP queue failed");
        if (s_tx_queue) { vQueueDelete(s_tx_queue); s_tx_queue = NULL; }
        if (s_rx_queue) { vQueueDelete(s_rx_queue); s_rx_queue = NULL; }
        return false;
    }

    s_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
    if (s_sock < 0)
    {
        ESP_LOGE(TAG, "socket failed errno=%d", errno);
        return false;
    }

    int enable = 1;
    if (setsockopt(s_sock, SOL_SOCKET, SO_BROADCAST,
                   &enable, sizeof(enable)) < 0)
    {
        ESP_LOGE(TAG, "setsockopt(SO_BROADCAST) failed errno=%d", errno);
        close(s_sock);
        s_sock = -1;
        return false;
    }

    struct sockaddr_in local;
    memset(&local, 0, sizeof(local));
    local.sin_family = AF_INET;
    local.sin_port = htons(APP_UDP_PORT);
    local.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(s_sock, (struct sockaddr *)&local, sizeof(local)) < 0)
    {
        ESP_LOGE(TAG, "bind port=%u failed errno=%d",
                 (unsigned)APP_UDP_PORT, errno);
        close(s_sock);
        s_sock = -1;
        return false;
    }

    const int flags = fcntl(s_sock, F_GETFL, 0);
    if ((flags < 0) ||
        (fcntl(s_sock, F_SETFL, flags | O_NONBLOCK) < 0))
    {
        ESP_LOGE(TAG, "set nonblock failed errno=%d", errno);
        close(s_sock);
        s_sock = -1;
        return false;
    }

    ESP_LOGI(TAG, "UDP ready port=%u role=%d",
             (unsigned)APP_UDP_PORT, (int)ConfigStore_GetRole());
    return true;
}

bool app_udp_post_tx(AppUdpType_t type, const CommandParam_t *param)
{
    if (!s_tx_queue || !param)
    {
        return false;
    }

    AppUdpTxItem_t item;
    memset(&item, 0, sizeof(item));
    item.type = type;
    item.param = *param;

    if (xQueueSend(s_tx_queue, &item, 0) != pdTRUE)
    {
        ESP_LOGW(TAG, "tx queue full, drop type=%s",
                 app_udp_type_name(type));
        return false;
    }
    return true;
}

bool app_udp_take_rx(AppUdpPacket_t *out)
{
    if (!s_rx_queue || !out)
    {
        return false;
    }
    return (xQueueReceive(s_rx_queue, out, 0) == pdTRUE);
}

static bool app_udp_send_broadcast(const uint8_t *data, size_t len)
{
    if ((s_sock < 0) || !data)
    {
        return false;
    }

    struct sockaddr_in dst;
    memset(&dst, 0, sizeof(dst));
    dst.sin_family = AF_INET;
    dst.sin_port = htons(APP_UDP_PORT);
    dst.sin_addr.s_addr = inet_addr(APP_UDP_BROADCAST_ADDR);

    const int sent = sendto(s_sock, data, len, 0,
                            (struct sockaddr *)&dst, sizeof(dst));
    if ((sent < 0) || ((size_t)sent != len))
    {
        if (!s_last_send_failed)
        {
            ESP_LOGW(TAG, "broadcast failed errno=%d", errno);
            s_last_send_failed = true;
        }
        return false;
    }
    if (s_last_send_failed)
    {
        ESP_LOGI(TAG, "broadcast recovered");
        s_last_send_failed = false;
    }
    return true;
}

static void app_udp_drain_tx(void)
{
    if (!s_tx_queue)
    {
        return;
    }

    for (uint8_t i = 0U; i < APP_UDP_MAX_TX_PER_POLL; i++)
    {
        if (xQueueReceive(s_tx_queue, &s_tx_item, 0) != pdTRUE)
        {
            break;
        }

        s_tx_seq++;
        if (s_tx_seq == 0U)
        {
            s_tx_seq = 1U;
        }

        size_t packet_len = 0U;
        if (!app_udp_encode(s_tx_item.type, s_tx_seq,
                            ConfigStore_GetNodeId(), &s_tx_item.param,
                            s_tx_buf, sizeof(s_tx_buf), &packet_len))
        {
            ESP_LOGW(TAG, "encode failed type=%s",
                     app_udp_type_name(s_tx_item.type));
            continue;
        }

        if (app_udp_send_broadcast(s_tx_buf, packet_len))
        {
            ESP_LOGD(TAG, "TX %s seq=%u station=%u len=%u",
                     app_udp_type_name(s_tx_item.type),
                     (unsigned)s_tx_seq, (unsigned)ConfigStore_GetNodeId(),
                     (unsigned)packet_len);
        }
    }
}

static void app_udp_drain_rx(void)
{
    /*
     * socket 已设为 O_NONBLOCK：
     * - 有包时 recvfrom 立即返回数据
     * - 没包时立即返回 -1，errno=EAGAIN/EWOULDBLOCK，break 退出
     * 这里再加一个每轮最多处理包数，避免收包洪泛拖住主循环。
     */
    for (uint8_t rx_count = 0U; rx_count < APP_UDP_MAX_RX_PER_POLL; rx_count++)
    {
        struct sockaddr_in src;
        socklen_t src_len = sizeof(src);
        const int len = recvfrom(s_sock, s_rx_buf, sizeof(s_rx_buf), 0,
                                 (struct sockaddr *)&src, &src_len);
        if (len < 0)
        {
            if ((errno != EAGAIN) && (errno != EWOULDBLOCK))
            {
                ESP_LOGW(TAG, "recvfrom failed errno=%d", errno);
            }
            break;
        }
        if (len == 0)
        {
            /* 合法但无 payload 的 UDP 空包，丢弃后继续 */
            continue;
        }

        if (!app_udp_decode(s_rx_buf, (size_t)len, &s_rx_pkt))
        {
            ESP_LOGW(TAG, "drop invalid udp packet len=%d", len);
            continue;
        }

        if (xQueueSend(s_rx_queue, &s_rx_pkt, 0) != pdTRUE)
        {
            if (!s_rx_full_logged)
            {
                ESP_LOGW(TAG, "rx queue full, drop type=%s",
                         app_udp_type_name(s_rx_pkt.type));
                s_rx_full_logged = true;
            }
            continue;
        }
        s_rx_full_logged = false;
    }
}

void app_udp_poll(void)
{
    if (s_sock < 0)
    {
        return;
    }
    app_udp_drain_tx();
    app_udp_drain_rx();
}
