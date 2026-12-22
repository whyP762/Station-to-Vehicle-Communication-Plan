#include "app_log.h"
#include "app_config.h"
#include "Log.h"

static void log_tx(const char* buffer, size_t buffer_size)
{
    /*
     * Log.c 默认 LOG_USE_QUEUE = 0，格式化字符串在栈上临时 buffer 中，
     * 因此这里必须阻塞发送，不能直接 DMA 发送栈上内存。
     */
    (void)HAL_UART_Transmit(&APP_LOG_UART_HANDLE,
                            (uint8_t*)buffer,
                            (uint16_t)buffer_size,
                            100U);
}

void AppLog_Init(void)
{
    LOG_Init(log_tx);
    LOG_Set_Level(LOG_LEVEL_DEBUG);
}
