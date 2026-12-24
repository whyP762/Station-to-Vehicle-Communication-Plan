#include "app_protocol.h"
#include "app_config.h"
#include "protocol.h"
#include "Log.h"
#include "app_commands.h"

static UART_protocol_t s_protocol = {0};

typedef struct
{
    uint8_t type;
    uint8_t len;
    uint8_t payload[UART_PROTOCOL_MAX_PAYLOAD_SIZE];
} AppProtocol_TxItem_t;

DECLARE_STATIC_QUEUE(APP_PROTOCOL_TX_QUEUE, AppProtocol_TxItem_t,
                     APP_PROTOCOL_TX_QUEUE_DEPTH)

static APP_PROTOCOL_TX_QUEUE_t s_tx_queue;


static uint8_t s_rx_dma_buf[APP_PROTOCOL_RX_BUFFER_SIZE];
static volatile uint16_t s_rx_len = 0;
static volatile bool s_rx_ready = false;
static volatile bool s_rx_error = false;

static const Custom_Frame_HT_T s_frame_cfg = {
    .Headerframe1 = APP_PROTOCOL_FRAME_HEADER1,
    .Headerframe2 = APP_PROTOCOL_FRAME_HEADER2,
    .Tailframe1   = APP_PROTOCOL_FRAME_TAIL1,
    .Tailframe2   = APP_PROTOCOL_FRAME_TAIL2
};

static bool protocol_tx(const uint8_t* data, uint16_t len)
{
    if ((data == NULL) || (len == 0U))
    {
        return false;
    }

    return HAL_UART_Transmit(&APP_PROTOCOL_UART_HANDLE,
                             (uint8_t*)data,
                             len,
                             50U) == HAL_OK;
}

static void protocol_on_frame(uint8_t frame_type, uint8_t frame_seq,
                              const uint8_t* frame_data, uint16_t frame_len)
{
    AppCommands_OnFrame(frame_type, frame_seq, frame_data, frame_len);
}

static void protocol_on_timeout(uint8_t frame_type, uint8_t frame_seq)
{
    LOG_WARN("ACK timeout type=0x%02X seq=%u", frame_type, frame_seq);
}

static uint32_t protocol_get_tick(void)
{
    return HAL_GetTick();
}

static void protocol_start_rx(void)
{
    if (HAL_UARTEx_ReceiveToIdle_DMA(&APP_PROTOCOL_UART_HANDLE,
                                     s_rx_dma_buf,
                                     sizeof(s_rx_dma_buf)) == HAL_OK)
    {
        /* 只关心中断和空闲事件，关闭半传输中断避免误触发回调 */
        __HAL_DMA_DISABLE_IT(APP_PROTOCOL_UART_HANDLE.hdmarx, DMA_IT_HT);
        s_rx_error = false;
    }
    else
    {
        s_rx_error = true;
    }
}

static void app_protocol_tx_drain(void)
{
    AppProtocol_TxItem_t item;

    while (!Uart_Protocol_IsWaitingAck(&s_protocol) &&
           APP_PROTOCOL_TX_QUEUE_PEEK(&s_tx_queue, &item))
    {
        if (!Uart_Protocol_Transmit_Frame(&s_protocol, item.payload,
                                          item.type, item.len))
        {
            break;
        }
        (void)APP_PROTOCOL_TX_QUEUE_POP(&s_tx_queue, &item);
    }
}

bool AppProtocol_Init(void)
{
    APP_PROTOCOL_TX_QUEUE_INIT(&s_tx_queue);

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
                                                APP_PROTOCOL_PARSE_TIMEOUT_MS);

    protocol_start_rx();
    return true;
}

void AppProtocol_Poll(void)
{
    if (s_rx_error)
    {
        protocol_start_rx();
    }

    if (s_rx_ready)
    {
        uint16_t rx_len = s_rx_len;
        s_rx_ready = false;

        if (!Uart_Protocol_ProcessReceivedDataBuffer(&s_protocol, s_rx_dma_buf, rx_len))
        {
            LOG_WARN("protocol rx queue full, dropped %u byte(s)", rx_len);
        }

        protocol_start_rx();
    }

    /* 每次处理一个字节并检查 ACK 超时/解析看门狗，必须每轮循环调用 */
    (void)Uart_Protocol_Loop(&s_protocol);
    app_protocol_tx_drain();
}

bool AppProtocol_Send(uint8_t type, const uint8_t* data, uint8_t len)
{
    if ((type == 0xFFU) || (len > UART_PROTOCOL_MAX_PAYLOAD_SIZE) ||
        ((data == NULL) && (len > 0U)))
    {
        return false;
    }

    AppProtocol_TxItem_t item;
    item.type = type;
    item.len = len;
    if (len > 0U)
    {
        memcpy(item.payload, data, len);
    }
    return APP_PROTOCOL_TX_QUEUE_PUSH(&s_tx_queue, item);
}

void AppProtocol_OnRxEvent(UART_HandleTypeDef* huart, uint16_t size)
{
    if (huart->Instance == APP_PROTOCOL_UART_INSTANCE)
    {
        s_rx_len = size;
        s_rx_ready = true;
    }
}

void AppProtocol_OnError(UART_HandleTypeDef* huart)
{
    if (huart->Instance == APP_PROTOCOL_UART_INSTANCE)
    {
        /*
         * ESP32 复位/上电期间 TX 引脚悬空可能产生帧错误/噪声/溢出，
         * HAL 会中止 DMA 接收，这里置标志由主循环重新挂起 DMA。
         */
        __HAL_UART_CLEAR_OREFLAG(huart);
        s_rx_error = true;
    }
}
