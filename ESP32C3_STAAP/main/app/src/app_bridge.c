#include "app_bridge.h"
#include "app_commands.h"
#include "app_udp.h"
#include "app_config.h"
#include "config_store.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "app_bridge";

static TickType_t s_last_station_tx_tick = 0U;
static bool s_station_tx_started = false;

static uint16_t s_last_vehicle_rx_station = 0U;
static uint16_t s_last_vehicle_rx_seq = 0U;
static bool s_have_last_vehicle_rx = false;

/* ======================== 站点：UART -> UDP ======================== */

static void app_bridge_station_poll(void)
{
    const bool changed = AppCommands_TakeStationCountsChanged();
    const TickType_t now = xTaskGetTickCount();
    if (!s_station_tx_started)
    {
        s_station_tx_started = true;
        s_last_station_tx_tick = now;
    }

    const bool due = (now - s_last_station_tx_tick) >=
                     pdMS_TO_TICKS(APP_UDP_BROADCAST_INTERVAL_MS);
    if (!changed && !due)
    {
        return;
    }

    Command_CountsReport_t report;
    if (!AppCommands_GetStationCounts(&report) ||
        (report.count > CMD_MAX_ROUTES))
    {
        return;
    }

    CommandParam_t param;
    memset(&param, 0, sizeof(param));
    param.counts_update.config_version = ConfigStore_GetConfigVersion();
    param.counts_update.dir = report.dir;
    param.counts_update.online = 1U;
    param.counts_update.count = report.count;
    memcpy(param.counts_update.items, report.items,
           sizeof(report.items[0]) * report.count);

    if (app_udp_post_tx(APP_UDP_TYPE_COUNTS_UPDATE, &param))
    {
        s_last_station_tx_tick = now;
        ESP_LOGD(TAG,
                 "station COUNTS_UPDATE enqueued seq? count=%u dir=%u ver=%lu",
                 (unsigned)report.count, (unsigned)report.dir,
                 (unsigned long)param.counts_update.config_version);
    }
}

/* ======================== 车辆：UDP -> UART ======================== */

static void app_bridge_vehicle_handle_counts(const AppUdpPacket_t *pkt)
{
    if (pkt->type != APP_UDP_TYPE_COUNTS_UPDATE)
    {
        return;
    }
    if (!AppCommands_IsLinkReady())
    {
        ESP_LOGD(TAG, "counts dropped: link not ready");
        return;
    }

    Route_ID_t route_id;
    if (!ConfigStore_GetVehicleRouteId(&route_id))
    {
        return;
    }

    const Command_CountsUpdate_t *update = &pkt->param.counts_update;
    if (update->count > CMD_MAX_ROUTES)
    {
        ESP_LOGW(TAG, "counts invalid count=%u", (unsigned)update->count);
        return;
    }

    bool found = false;
    uint8_t waiting = 0U;
    for (uint8_t i = 0U; i < update->count; i++)
    {
        if (update->items[i].route_id == route_id)
        {
            found = true;
            waiting = update->items[i].waiting;
            break;
        }
    }
    if (!found)
    {
        ESP_LOGD(TAG, "station=%u counts no route=%u",
                 (unsigned)pkt->station_id, (unsigned)route_id);
        return;
    }

    /* 同一站点同一 seq 重复收到时忽略（UDP 可能重复/重排） */
    if (s_have_last_vehicle_rx &&
        (s_last_vehicle_rx_station == pkt->station_id) &&
        (s_last_vehicle_rx_seq == pkt->seq))
    {
        return;
    }
    s_have_last_vehicle_rx = true;
    s_last_vehicle_rx_station = pkt->station_id;
    s_last_vehicle_rx_seq = pkt->seq;

    CommandParam_t param;
    memset(&param, 0, sizeof(param));
    param.counts_update.config_version = ConfigStore_GetConfigVersion();
    param.counts_update.dir = update->dir;
    param.counts_update.online = update->online;
    param.counts_update.count = 1U;
    param.counts_update.items[0].route_id = route_id;
    param.counts_update.items[0].waiting = waiting;

    if (!AppCommands_Send(CMD_COUNTS_UPDATE, &param))
    {
        ESP_LOGW(TAG, "COUNTS_UPDATE -> STM32 failed");
        return;
    }
    ESP_LOGI(TAG, "TX COUNTS_UPDATE <- station=%u seq=%u route=%u waiting=%u",
             (unsigned)pkt->station_id, (unsigned)pkt->seq,
             (unsigned)route_id, (unsigned)waiting);
}

static void app_bridge_station_handle_packet(const AppUdpPacket_t *pkt)
{
    /* CLEAR_REQ 等跨站流程后续在这里接入 UART 命令 */
    ESP_LOGD(TAG, "station rx type=%u seq=%u station=%u",
             (unsigned)pkt->type, (unsigned)pkt->seq,
             (unsigned)pkt->station_id);
}

void app_bridge_poll(void)
{
    const Config_Role_t role = ConfigStore_GetRole();

    AppUdpPacket_t packet;
    while (app_udp_take_rx(&packet))
    {
        if (role == CONFIG_ROLE_VEHICLE)
        {
            app_bridge_vehicle_handle_counts(&packet);
        }
        else if (role == CONFIG_ROLE_STATION)
        {
            app_bridge_station_handle_packet(&packet);
        }
    }

    if (role == CONFIG_ROLE_STATION)
    {
        app_bridge_station_poll();
    }
}
