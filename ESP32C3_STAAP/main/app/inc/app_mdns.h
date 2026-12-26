#ifndef __APP_MDNS_H__
#define __APP_MDNS_H__

#include <stdbool.h>

/*
 * 启动 mDNS 并注册 HTTP 服务（每个 AP 网络内同角色只有一个设备）：
 *   站点：station.local
 *   车辆：vehicle.local
 *   未配置角色：bus-node.local
 */
bool app_mdns_init(void);

/* 返回如 "station.local"，未初始化时返回空字符串 */
const char *app_mdns_get_hostname(void);

/* 返回如 "http://station.local/"，未初始化时返回空字符串 */
const char *app_mdns_get_url(void);

#endif // !__APP_MDNS_H__
