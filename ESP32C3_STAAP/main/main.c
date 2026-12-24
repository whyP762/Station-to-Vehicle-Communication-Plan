/*
 * SPDX-FileCopyrightText: 2010-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include "app_config.h"
#include "board.h"
#include "protocol_port.h"
#include "config_store.h"
#include "app_commands.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "Command_define.h"

static const char *TAG = "app";

void app_main(void)
{
    board_init();
    ConfigStore_Init();

    if (!protocol_port_init())
    {
        ESP_LOGE(TAG, "protocol init failed");
        return;
    }

    TickType_t last_blink_tick = xTaskGetTickCount();
    TickType_t last_heartbeat_tick = xTaskGetTickCount();
    while (1)
    {
        protocol_port_poll(PROTOCOL_POLL_INTERVAL_MS);

        TickType_t now = xTaskGetTickCount();
        if ((now - last_blink_tick) >= pdMS_TO_TICKS(LED_BLINK_INTERVAL_MS))
        {
            last_blink_tick = now;
            board_led_toggle();
        }
        if (AppCommands_IsLinkReady() &&
            ((now - last_heartbeat_tick) >= pdMS_TO_TICKS(CMD_HEARTBEAT_INTERVAL_MS)))
        {
            /* 只有发送成功（未被停等挡掉）才推进心跳计时，避免漏掉整拍 */
            if (protocol_port_send(CMD_LINK_HEARTBEAT, NULL, 0))
            {
                last_heartbeat_tick = now;
            }
        }
        
    }
}
