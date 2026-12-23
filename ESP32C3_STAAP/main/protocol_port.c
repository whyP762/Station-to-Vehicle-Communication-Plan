#include "protocol_port.h"
#include "app_config.h"
#include "protocol.h"
#include "Command_type.h"
#include "config_store.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static const char *TAG = "proto";

static QueueHandle_t s_uart_queue;
static UART_protocol_t s_protocol = {0};

static const Custom_Frame_HT_T s_frame_cfg = {
    .Headerframe1 = PROTOCOL_FRAME_HEADER1,
    .Headerframe2 = PROTOCOL_FRAME_HEADER2,
    .Tailframe1 = PROTOCOL_FRAME_TAIL1,
    .Tailframe2 = PROTOCOL_FRAME_TAIL2,
};

static uint32_t protocol_get_tick(void)
{
    return (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
}

static bool protocol_tx(const uint8_t* data, uint16_t len)
{
    if ((data == NULL) || (len == 0U))
    {
        return false;
    }

    /*
     * tx_buffer_size=0 时 uart_write_bytes 会阻塞到数据全部发出。
     * 协议帧在栈上生成，阻塞发送可以避免 buffer 生命周期问题。
     */
    int written = uart_write_bytes(PROTOCOL_UART_PORT, data, len);
    return written == (int)len;
}

static void protocol_on_frame(uint8_t frame_type, uint8_t frame_seq,
                              const uint8_t* payload, uint16_t len)
{
    ESP_LOGD(TAG, "RX frame type=0x%02X(%s) seq=%u len=%u",
             frame_type, Command_GetName(frame_type),
             frame_seq, (unsigned)len);
    if ((payload != NULL) && (len > 0U))
    {
        ESP_LOG_BUFFER_HEX(TAG, payload, len);
    }

    switch (frame_type)
    {
    case CMD_CFG_GET:
        ESP_LOGI(TAG, "Received CFG_GET command");
        Command_CfgData_t cfg;
        if (!ConfigStore_GetCfgData(&cfg))
        {
            ESP_LOGW(TAG, "Failed to get config data");
            break;
        }
        uint8_t temp_buffer[256];
        size_t encode_len = Command_CfgData_Encode(&cfg, temp_buffer, sizeof(temp_buffer));
        if (encode_len == 0)
        {
            ESP_LOGW(TAG, "Failed to encode CFG_DATA response");
            break;
        }
        protocol_port_send(CMD_CFG_DATA, temp_buffer, (uint8_t)encode_len);
        break;
    case CMD_CFG_DATA:
    {
        Command_CfgData_t cfg;
        if (!Command_CfgData_Decode(payload, len, &cfg))
        {
            ESP_LOGW(TAG, "CFG_DATA decode failed");
            break;
        }
        ESP_LOGD(TAG, "CFG_DATA ver=%lu route_count=%u",
                 (unsigned long)cfg.config_version, cfg.route_count);
        for (uint8_t i = 0; i < cfg.route_count; i++)
        {
            ESP_LOGD(TAG, "  route[%u] id=%u name=%s",
                     i, (unsigned)cfg.routes[i].route_id, cfg.routes[i].name);
        }
        break;
    }

    default:
        break;
    }
}

static void protocol_on_timeout(uint8_t frame_type, uint8_t frame_seq)
{
    ESP_LOGW(TAG, "ACK timeout type=0x%02X seq=%u", frame_type, frame_seq);
}

static void protocol_uart_init(void)
{
    const uart_config_t uart_cfg = {
        .baud_rate = PROTOCOL_UART_BAUD_RATE,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    ESP_ERROR_CHECK(uart_driver_install(PROTOCOL_UART_PORT,
                                        PROTOCOL_UART_RX_BUFFER_SIZE,
                                        PROTOCOL_UART_TX_BUFFER_SIZE,
                                        PROTOCOL_UART_EVENT_QUEUE_SIZE,
                                        &s_uart_queue,
                                        0));
    ESP_ERROR_CHECK(uart_param_config(PROTOCOL_UART_PORT, &uart_cfg));
    ESP_ERROR_CHECK(uart_set_pin(PROTOCOL_UART_PORT,
                                 PROTOCOL_UART_TX_PIN,
                                 PROTOCOL_UART_RX_PIN,
                                 UART_PIN_NO_CHANGE,
                                 UART_PIN_NO_CHANGE));
}

static bool protocol_init(void)
{
    const Uart_Protocol_FunctionsParameters proto_param = {
        .Head_Tial_Frame_struct = s_frame_cfg,
        .transmit_function = protocol_tx,
        .frame_received_handler = protocol_on_frame,
    };

    if (!Uart_Protocol_Init(&s_protocol, proto_param))
    {
        return false;
    }

    const Uart_Protocol_ACKFunctionsParameters ack_param = {
        .timeout_handler = protocol_on_timeout,
        .GetTick = protocol_get_tick,
    };
    (void)Uart_Protocol_Register_ACK(&s_protocol, ack_param);
    (void)Uart_Protocol_Register_Parse_WatchDog(&s_protocol,
                                                protocol_get_tick,
                                                PROTOCOL_PARSE_TIMEOUT_MS);
    return true;
}

static void protocol_feed_bytes(const uint8_t* data, size_t len)
{
    size_t offset = 0;

    while (offset < len)
    {
        size_t chunk = len - offset;
        if (chunk > PROTOCOL_RX_CHUNK_SIZE)
        {
            chunk = PROTOCOL_RX_CHUNK_SIZE;
        }

        if (!Uart_Protocol_ProcessReceivedDataBuffer(&s_protocol,
                                                     (uint8_t*)(data + offset),
                                                     chunk))
        {
            ESP_LOGW(TAG, "protocol rx queue full, dropped %u byte(s)", (unsigned)chunk);
        }

        /* Uart_Protocol_Loop 每次只处理一个字节，同时检查 ACK 超时和解析看门狗 */
        for (size_t i = 0; i < chunk; ++i)
        {
            (void)Uart_Protocol_Loop(&s_protocol);
        }

        offset += chunk;
    }
}

static void handle_uart_event(const uart_event_t* event)
{
    static uint8_t rx_buf[256];

    switch (event->type)
    {
    case UART_DATA:
    {
        size_t remaining = event->size;
        while (remaining > 0)
        {
            size_t chunk = remaining;
            if (chunk > sizeof(rx_buf))
            {
                chunk = sizeof(rx_buf);
            }

            int len = uart_read_bytes(PROTOCOL_UART_PORT, rx_buf, (uint32_t)chunk, 0);
            if (len <= 0)
            {
                break;
            }

            protocol_feed_bytes(rx_buf, (size_t)len);
            remaining -= (size_t)len;
        }
        break;
    }

    case UART_FIFO_OVF:
    case UART_BUFFER_FULL:
        ESP_LOGW(TAG, "UART RX overflow, flushing");
        uart_flush_input(PROTOCOL_UART_PORT);
        xQueueReset(s_uart_queue);
        break;

    case UART_PARITY_ERR:
    case UART_FRAME_ERR:
        ESP_LOGW(TAG, "UART frame/parity error: %d", (int)event->type);
        break;

    default:
        break;
    }
}

bool protocol_port_init(void)
{
    protocol_uart_init();
    if (!protocol_init())
    {
        return false;
    }

    ESP_LOGI(TAG, "UART%d ready: TX=GPIO%d RX=GPIO%d %d 8N1",
             (int)PROTOCOL_UART_PORT,
             (int)PROTOCOL_UART_TX_PIN,
             (int)PROTOCOL_UART_RX_PIN,
             PROTOCOL_UART_BAUD_RATE);
    return true;
}

void protocol_port_poll(uint32_t timeout_ms)
{
    /*
     * 默认 100Hz tick 下，pdMS_TO_TICKS(小于10ms) 可能为 0；
     * 必须保证至少阻塞 1 个 tick，否则会饿死 IDLE 任务触发 task_wdt。
     */
    TickType_t wait_ticks = pdMS_TO_TICKS(timeout_ms);
    if (wait_ticks == 0)
    {
        wait_ticks = 1;
    }

    uart_event_t event;
    if (xQueueReceive(s_uart_queue, &event, wait_ticks) == pdTRUE)
    {
        handle_uart_event(&event);
    }
    else
    {
        /* 没有串口数据时也要驱动协议循环，用于 ACK 超时重传/解析看门狗 */
        (void)Uart_Protocol_Loop(&s_protocol);
    }
}

bool protocol_port_send(uint8_t type, const uint8_t* payload, uint8_t len)
{
    return Uart_Protocol_Transmit_Frame(&s_protocol, payload, type, len);
}
