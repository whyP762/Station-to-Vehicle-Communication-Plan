#ifndef __APP_BRIDGE_H__
#define __APP_BRIDGE_H__

/*
 * UART 命令层与 UDP 网络层之间的桥接层：
 * - 站点：把 AppCommands 缓存的 COUNTS_REPORT 投递到 app_udp 发送队列
 * - 车辆：从 app_udp 接收队列取包，过滤后转成 UART 命令
 * 这样 app_commands 和 app_udp 之间不互相 include / 直接调用。
 */
void app_bridge_poll(void);

#endif // !__APP_BRIDGE_H__
