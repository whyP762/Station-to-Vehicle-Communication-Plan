#ifndef __CONFIG_H__
#define __CONFIG_H__

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "Station_type.h"
#include "Route_type.h"

#define CONFIG_MAGIC                 0x4253U   /* "BS" */
#define CONFIG_FORMAT_VERSION        1U
#define CONFIG_SERIALIZED_MAX_SIZE   4096U

/*
 * 站点配置字段表（X-Macro）：
 * X_U16(字段名, 字段数字ID)
 * X_STR(字段名, 最大数组长度, 字段数字ID)
 *
 * 字段数字ID预留给后续TLV/调试用途；当前位置式快照按字段表顺序写入。
 */
#define STATION_CONFIG_FIELDS(X_U16, X_STR) \
    X_U16(id,          0x01)                 \
    X_STR(name,        STATION_NAME_MAX_LEN,        0x02) \
    X_STR(AP_name,     STATION_AP_NAME_MAX_LEN,     0x03) \
    X_STR(AP_password, STATION_AP_PASSWORD_MAX_LEN, 0x04) \
    X_STR(IP_address,  STATION_IP_ADDRESS_MAX_LEN,  0x05)

#define ROUTE_CONFIG_FIELDS(X_U16, X_STR) \
    X_U16(id,   0x10)                     \
    X_STR(name, ROUTE_NAME_MAX_LEN, 0x11)

/*
 * 配置快照二进制格式（位置式、大端序）：
 *
 * [magic:2][format_version:1][config_version:4][station_count:1]
 * repeat station_count:
 *   [id:2]
 *   [name_len:1][name bytes...]
 *   [AP_name_len:1][AP_name bytes...]
 *   [AP_password_len:1][AP_password bytes...]
 *   [IP_address_len:1][IP_address bytes...]
 * [route_count:1]
 * repeat route_count:
 *   [id:2]
 *   [name_len:1][name bytes...]
 *   [station_count:1]
 *   repeat station_count:
 *     [station_id:2]
 * [crc32:4]  覆盖前面所有字节（CRC-32/ISO-HDLC）
 */

/* 校验站点表和路线表的一致性 */
bool Config_Validate(const Station_List_t *stations, const Route_List_t *routes);

/*
 * 序列化配置快照。
 * 返回写入的字节数；参数错误、校验失败或缓冲区不足返回 0。
 */
size_t Config_Serialize(const Station_List_t *stations,
                        const Route_List_t *routes,
                        uint32_t config_version,
                        uint8_t *buffer,
                        size_t buffer_size);

/*
 * 反序列化配置快照。
 * 成功返回 true，并填充 stations/routes/out_version。
 * 失败返回 false，stations/routes 会被重置为空表。
 */
bool Config_Deserialize(const uint8_t *buffer,
                        size_t length,
                        Station_List_t *stations,
                        Route_List_t *routes,
                        uint32_t *out_version);

#endif // !__CONFIG_H__
