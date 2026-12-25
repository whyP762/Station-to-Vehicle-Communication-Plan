#ifndef __COMMAND_DEFINE_H__
#define __COMMAND_DEFINE_H__

/*
 * 应用层命令表：新增命令只需要在这张表里加一行，
 * 枚举值和名字表会自动生成。
 * 注意：0xFF 保留给协议层 ACK，命令 ID 不要复用。
 */
#define APP_COMMAND_LIST(X)        \
    X(CFG_GET,        0x01)        \
    X(CFG_DATA,       0x02)        \
    X(CFG_SET_REQ,    0x03)        \
    X(CFG_SET_ACK,    0x04)        \
    X(COUNTS_REPORT,  0x10)        \
    X(COUNTS_UPDATE,  0x11)        \
    X(CLEAR_REQ,      0x12)        \
    X(CLEAR_FORWARD,  0x13)        \
    X(CLEAR_DONE,     0x14)        \
    X(NET_STATUS,     0x20)        \
    X(LINK_HEARTBEAT, 0x21)        \
    X(LINK_SYN,       0x22)        \
    X(LINK_SYN_ACK,   0x23)        \
    X(LINK_ACK,       0x24)        \
    X(TIME_SET,       0x30)        \
    X(TIME_REPORT,    0x31)        \
    X(SYSTEM_STATUS,  0x32)

#define COMMAND_ENUM_ENTRY(name, id) CMD_##name = (id),

typedef enum
{
    APP_COMMAND_LIST(COMMAND_ENUM_ENTRY)
} CommandType_t;

#undef COMMAND_ENUM_ENTRY

#define CMD_MAX_ROUTES             8U

/* 节点角色（CFG_DATA 等命令用于区分站点端/车辆端） */
#define CMD_NODE_ROLE_UNKNOWN      0U
#define CMD_NODE_ROLE_STATION      1U
#define CMD_NODE_ROLE_VEHICLE      2U

/* NET_STATUS.state */
#define CMD_NET_STATE_DISCONNECTED 0U
#define CMD_NET_STATE_SCANNING     1U
#define CMD_NET_STATE_CONNECTED    2U
#define CMD_NET_STATE_ERROR        3U

#endif // !__COMMAND_DEFINE_H__
