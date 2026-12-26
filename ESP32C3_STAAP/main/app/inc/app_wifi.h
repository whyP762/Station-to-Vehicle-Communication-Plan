#ifndef __APP_WIFI_H__
#define __APP_WIFI_H__

#include <stdbool.h>
#include "esp_wifi.h"
#include "esp_netif.h"

#define APP_WIFI_DEFAULT_SCAN_LIST_SIZE 10


/* 初始化并启动站点侧 SoftAP（当前为固定测试参数，后续从 ConfigStore 读取） */
bool app_wifi_init(void);

/* 主循环轮询：处理 esp_event 任务投递过来的 WiFi/IP 事件队列 */
void app_wifi_poll(void);

void app_wifi_scan_start(void);
void app_wifi_scan_stop(void);
void app_wifi_scan_recordsForeach(void (*cb)(wifi_ap_record_t* cur));


#endif // !__APP_WIFI_H__
