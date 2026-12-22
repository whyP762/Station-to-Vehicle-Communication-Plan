/*
 * SPDX-FileCopyrightText: 2010-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include "app_config.h"
#include "board.h"
#include "protocol_port.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "app";

void app_main(void)
{
    board_init();

    if (!protocol_port_init())
    {
        ESP_LOGE(TAG, "protocol init failed");
        return;
    }

    TickType_t last_blink_tick = xTaskGetTickCount();

    while (1)
    {
        protocol_port_poll(PROTOCOL_POLL_INTERVAL_MS);

        TickType_t now = xTaskGetTickCount();
        if ((now - last_blink_tick) >= pdMS_TO_TICKS(LED_BLINK_INTERVAL_MS))
        {
            last_blink_tick = now;
            uint8_t temp = 0;
            protocol_port_send(23,&temp,1);
            board_led_toggle();
        }
    }
}
