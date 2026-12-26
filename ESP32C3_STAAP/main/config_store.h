#ifndef __CONFIG_STORE_H__
#define __CONFIG_STORE_H__

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "app_nvs.h"
#include "Command_type.h"
#include "Station_type.h"
#include "Route_type.h"

/* NVS 角色测试开关：每次编译只允许打开一个角色 */
#define APP_NVS_TEST_STATION_ROLE 0U
#define APP_NVS_TEST_VEHICLE_ROLE 0U

#if (APP_NVS_TEST_STATION_ROLE && APP_NVS_TEST_VEHICLE_ROLE)
#error "Only one of APP_NVS_TEST_STATION_ROLE / APP_NVS_TEST_VEHICLE_ROLE can be 1"
#endif

#define CONFIG_NVS_MAGIC          0x4253U
/* v3：Config_Station_t 增加站点自身 AP 配置（SSID/密码/信道） */
#define CONFIG_NVS_FORMAT_VERSION 3U

typedef enum
{
    CONFIG_ROLE_UNKNOWN = 0,
    CONFIG_ROLE_STATION,
    CONFIG_ROLE_VEHICLE
} Config_Role_t;

/*
 * 本端配置运行态：
 * - 站点端：local.station.route_count + routes[]（route_id + name 摘要）
 * - 车辆端：local.vehicle（一条 Route + 内嵌 StationList）
 * role/node_id/config_version 是两端公共元信息，不放进各分支里重复保存。
 */
typedef struct ConfigBaseinfo
{
    uint16_t      magic;
    uint16_t      format_version;
    Config_Role_t role;
    uint16_t      node_id;
    uint32_t      config_version;
} ConfigBaseinfo_t;

/* 本端自己的 SoftAP 配置（站点/车辆各一份） */
typedef struct Config_Ap
{
    char ssid[STATION_AP_NAME_MAX_LEN];
    char password[STATION_AP_PASSWORD_MAX_LEN];
    uint8_t channel;
} Config_Ap_t;

typedef struct Config_Station
{
    Config_Ap_t ap;
    uint8_t route_count;
    Command_CfgRoute_t routes[CMD_MAX_ROUTES];
} Config_Station_t;

typedef struct ConfigStore
{
    ConfigBaseinfo_t baseinfo;

    union
    {
        Config_Station_t station;
        Route_Node_t vehicle;
    } local;
} ConfigStore_t;

/* 初始化配置存储 */
void ConfigStore_Init(void);

/* 配置存储是否已初始化完成（握手回复 SYN_ACK 前检查） */
bool ConfigStore_IsReady(void);

/* 把本端站点视图转换为 CFG_DATA 协议 DTO，供 CFG_GET 回复使用 */
bool ConfigStore_GetCfgData(Command_CfgData_t *out);

/* 当前 NVS 中保存的角色（未初始化或未配置时返回 CONFIG_ROLE_UNKNOWN） */
Config_Role_t ConfigStore_GetRole(void);

/* 站点端判断某个 route_id 是否属于本站点配置 */
bool ConfigStore_HasStationRoute(Route_ID_t route_id);

/* 调试/只读导出接口（内部加锁拷贝） */
uint16_t ConfigStore_GetNodeId(void);
uint32_t ConfigStore_GetConfigVersion(void);
/* 车辆端只取 route_id，避免把整条 Route_Node_t 拷到小栈上 */
bool ConfigStore_GetVehicleRouteId(Route_ID_t *out);
bool ConfigStore_GetStationConfig(Config_Station_t *out);
bool ConfigStore_GetVehicleConfig(Route_Node_t *out);
bool ConfigStore_GetVehicleAp(Config_Ap_t *out);

/*
 * 调试/配置入口：校验并整体写入站点或车辆 NVS 配置。
 * - 成功后 config_version 自动 +1（从 1 开始，避开 0）
 * - out_version 可选，返回新的配置版本
 * - 内部加锁，避免与主循环读取并发
 */
bool ConfigStore_UpdateStation(const Config_Station_t *station,
                               uint16_t node_id,
                               uint32_t *out_version);
bool ConfigStore_UpdateVehicle(const Route_Node_t *route,
                               const Config_Ap_t *ap,
                               uint16_t node_id,
                               uint32_t *out_version);

/* 测试用：按当前测试开关往 NVS 写入站点/车辆测试配置 */
void test_nvs_role(void);

#endif // !__CONFIG_STORE_H__
