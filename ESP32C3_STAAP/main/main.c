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
#include "app_wifi.h"
#include "app_udp.h"
#include "app_bridge.h"
#include "app_mdns.h"
#include "app_http.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "Command_define.h"

static const char *TAG = "app";

void app_main(void)
{
    board_init();
#if (APP_NVS_TEST_STATION_ROLE || APP_NVS_TEST_VEHICLE_ROLE)
    test_nvs_role();
#endif
    ConfigStore_Init();

    if (!app_wifi_init())
    {
        ESP_LOGE(TAG, "app_wifi_init failed");
    }
    if (!app_udp_init())
    {
        ESP_LOGE(TAG, "app_udp_init failed");
    }

    app_http_init();

    if (!app_mdns_init())
    {
        ESP_LOGE(TAG, "app_mdns_init failed");
    }

    if (!protocol_port_init())
    {
        ESP_LOGE(TAG, "protocol init failed");
        return;
    }

    TickType_t last_blink_tick = xTaskGetTickCount();
    TickType_t last_heartbeat_tick = xTaskGetTickCount();
#if APP_CMD_TEST_COUNTS_UPDATE
    bool test_link_was_ready = false;
    bool test_counts_sent = false;
    TickType_t test_link_ready_tick = 0;
#endif
    while (1)
    {
        protocol_port_poll(PROTOCOL_POLL_INTERVAL_MS);
        app_udp_poll();
        app_bridge_poll();
        app_http_poll();
        app_wifi_poll();
        app_wifi_scan_start();

        TickType_t now = xTaskGetTickCount();
        if ((now - last_blink_tick) >= pdMS_TO_TICKS(LED_BLINK_INTERVAL_MS))
        {
            last_blink_tick = now;
            board_led_toggle();
        }
#if APP_CMD_TEST_COUNTS_UPDATE
        /* 等 CFG_DATA 下发并被 STM32 应用后再发测试人数，避免版本校验拒绝 */
        const bool link_ready = AppCommands_IsLinkReady();
        if (link_ready && !test_link_was_ready)
        {
            test_link_ready_tick = now;
        }
        test_link_was_ready = link_ready;
        if (link_ready && !test_counts_sent &&
            ((now - test_link_ready_tick) >= pdMS_TO_TICKS(1500U)))
        {
            test_counts_sent = true;
            if (ConfigStore_GetRole() == CONFIG_ROLE_VEHICLE)
            {
                CommandParam_t test_param = {0};
                Command_CfgData_t cfg;
                if (ConfigStore_GetCfgData(&cfg) && (cfg.route_count > 0U))
                {
                    test_param.counts_update.config_version = cfg.config_version;
                    test_param.counts_update.dir = 0U;
                    test_param.counts_update.online = 1U;
                    test_param.counts_update.count = 1U;
                    test_param.counts_update.items[0].route_id =
                        cfg.routes[0].route_id;
                    test_param.counts_update.items[0].waiting = 7U;
                    if (AppCommands_Send(CMD_COUNTS_UPDATE, &test_param))
                    {
                        ESP_LOGI(TAG, "TEST: COUNTS_UPDATE enqueued");
                    }
                }
            }
        }
#endif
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
