#ifndef __APP_WIFI_H__
#define __APP_WIFI_H__

#include <stdbool.h>

/* 初始化并启动站点侧 SoftAP（当前为固定测试参数，后续从 ConfigStore 读取） */
bool app_wifi_init(void);

#endif // !__APP_WIFI_H__
