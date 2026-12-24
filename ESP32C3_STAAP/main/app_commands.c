#include "app_commands.h"
#include "protocol_port.h"
#include "config_store.h"
#include "Command_type.h"
#include "esp_log.h"

static const char *TAG = "cmd";
static bool s_link_established = false;

bool AppCommands_IsLinkReady(void)
{
    return s_link_established;
}

void AppCommands_OnFrame(uint8_t frame_type, uint8_t frame_seq,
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
    case CMD_LINK_SYN:
    {
        if (!ConfigStore_IsReady())
        {
            ESP_LOGW(TAG, "LINK_SYN received before config ready");
            break;
        }
        s_link_established = false;
        ESP_LOGI(TAG, "LINK_SYN -> LINK_SYN_ACK");
        if (!protocol_port_send(CMD_LINK_SYN_ACK, NULL, 0))
        {
            ESP_LOGW(TAG, "Failed to enqueue LINK_SYN_ACK");
        }
        break;
    }
    case CMD_LINK_ACK:
    {
        if (!s_link_established)
        {
            s_link_established = true;
            ESP_LOGI(TAG, "Link established");
        }
        break;
    }
    case CMD_CFG_GET:
    {
        if (!s_link_established)
        {
            ESP_LOGW(TAG, "CFG_GET received before link established");
            break;
        }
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
        if (!protocol_port_send(CMD_CFG_DATA, temp_buffer, (uint8_t)encode_len))
        {
            ESP_LOGW(TAG, "Failed to enqueue CFG_DATA response");
        }
        break;
    }
    case CMD_CFG_DATA:
    {
        Command_CfgData_t cfg;
        if (!Command_CfgData_Decode(payload, len, &cfg))
        {
            ESP_LOGW(TAG, "CFG_DATA decode failed");
            break;
        }
        ESP_LOGD(TAG, "CFG_DATA ver=%lu role=%u route_count=%u",
                 (unsigned long)cfg.config_version,
                 (unsigned)cfg.role, cfg.route_count);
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
