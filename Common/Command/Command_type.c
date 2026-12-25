#include "Command_type.h"
#include "protocol.h"
#include <string.h>

/* ======================== 编码/解码游标 ======================== */

typedef struct
{
    uint8_t *data;
    size_t capacity;
    size_t pos;
    bool ok;
} cmd_writer_t;

typedef struct
{
    const uint8_t *data;
    size_t length;
    size_t pos;
    bool ok;
} cmd_reader_t;

static void writer_init(cmd_writer_t *w, uint8_t *buffer, size_t buffer_size)
{
    w->data = buffer;
    w->capacity = buffer_size;
    w->pos = 0;
    w->ok = (buffer != NULL);
}

static uint8_t *writer_take(cmd_writer_t *w, size_t length)
{
    if (!w->ok || (w->pos + length > w->capacity))
    {
        w->ok = false;
        return NULL;
    }
    uint8_t *ptr = w->data + w->pos;
    w->pos += length;
    return ptr;
}

static void writer_u8(cmd_writer_t *w, uint8_t value)
{
    uint8_t *p = writer_take(w, 1U);
    if (p)
    {
        p[0] = value;
    }
}

static void writer_u16(cmd_writer_t *w, uint16_t value)
{
    uint8_t *p = writer_take(w, 2U);
    if (p)
    {
        wr_u16_be(p, value);
    }
}

static void writer_u32(cmd_writer_t *w, uint32_t value)
{
    uint8_t *p = writer_take(w, 4U);
    if (p)
    {
        wr_u32_be(p, value);
    }
}

static size_t cmd_str_len(const char *str, size_t max_len)
{
    size_t len = 0;
    if (!str)
    {
        return 0;
    }
    while ((len < max_len) && (str[len] != '\0'))
    {
        len++;
    }
    return len;
}

static void writer_str(cmd_writer_t *w, const char *str, size_t max_len)
{
    size_t len = cmd_str_len(str, max_len);
    if (len >= max_len)
    {
        len = (max_len > 0U) ? (max_len - 1U) : 0U;
    }
    writer_u8(w, (uint8_t)len);
    uint8_t *p = writer_take(w, len);
    if (p && (len > 0U))
    {
        memcpy(p, str, len);
    }
}

static void reader_init(cmd_reader_t *r, const uint8_t *buffer, size_t length)
{
    r->data = buffer;
    r->length = length;
    r->pos = 0;
    r->ok = (buffer != NULL);
}

static const uint8_t *reader_take(cmd_reader_t *r, size_t length)
{
    if (!r->ok || (r->pos + length > r->length))
    {
        r->ok = false;
        return NULL;
    }
    const uint8_t *ptr = r->data + r->pos;
    r->pos += length;
    return ptr;
}

static uint8_t reader_u8(cmd_reader_t *r)
{
    const uint8_t *p = reader_take(r, 1U);
    return p ? p[0] : 0U;
}

static uint16_t reader_u16(cmd_reader_t *r)
{
    const uint8_t *p = reader_take(r, 2U);
    return p ? rd_u16_be(p) : 0U;
}

static uint32_t reader_u32(cmd_reader_t *r)
{
    const uint8_t *p = reader_take(r, 4U);
    return p ? rd_u32_be(p) : 0U;
}

static void reader_str(cmd_reader_t *r, char *dst, size_t dst_size)
{
    if (!dst || (dst_size == 0U))
    {
        r->ok = false;
        return;
    }
    const uint8_t len = reader_u8(r);
    if (!r->ok || (len >= dst_size))
    {
        r->ok = false;
        return;
    }
    const uint8_t *p = reader_take(r, len);
    if (!p)
    {
        r->ok = false;
        return;
    }
    memcpy(dst, p, len);
    dst[len] = '\0';
}

/* ======================== 命令名 ======================== */

const char *Command_GetName(uint8_t cmd)
{
    switch (cmd)
    {
#define COMMAND_NAME_CASE(name, id) case CMD_##name: return #name;
        APP_COMMAND_LIST(COMMAND_NAME_CASE)
#undef COMMAND_NAME_CASE
    default:
        return "UNKNOWN";
    }
}

/* ======================== codec 公共函数 ======================== */

typedef bool (*CommandEncodeFn_t)(const CommandParam_t *param,
                                  uint8_t *buffer, size_t buffer_size,
                                  size_t *out_len);
typedef bool (*CommandDecodeFn_t)(const uint8_t *buffer, size_t length,
                                  CommandParam_t *param);

static void encode_count_items(cmd_writer_t *w, uint8_t count,
                               const Command_CountItem_t *items)
{
    for (uint8_t i = 0; i < count; i++)
    {
        writer_u16(w, items[i].route_id);
        writer_u8(w, items[i].waiting);
    }
}

static bool decode_count_items(cmd_reader_t *r, uint8_t count,
                               Command_CountItem_t *items)
{
    for (uint8_t i = 0; i < count; i++)
    {
        items[i].route_id = reader_u16(r);
        items[i].waiting = reader_u8(r);
        if (!r->ok)
        {
            return false;
        }
    }
    return true;
}

/* ======================== 无负载命令 ======================== */

static bool encode_empty(const CommandParam_t *param, uint8_t *buffer,
                         size_t buffer_size, size_t *out_len)
{
    (void)param;
    (void)buffer;
    (void)buffer_size;
    if (!out_len)
    {
        return false;
    }
    *out_len = 0U;
    return true;
}

static bool decode_empty(const uint8_t *buffer, size_t length,
                         CommandParam_t *param)
{
    (void)buffer;
    (void)param;
    return length == 0U;
}

/* ======================== CFG_DATA ======================== */

static bool encode_cfg_data(const CommandParam_t *param, uint8_t *buffer,
                            size_t buffer_size, size_t *out_len)
{
    if (!param || !buffer || !out_len)
    {
        return false;
    }
    const Command_CfgData_t *cmd = &param->cfg_data;
    if (cmd->route_count > CMD_MAX_ROUTES)
    {
        return false;
    }
    if (cmd->role == CMD_NODE_ROLE_UNKNOWN)
    {
        if (cmd->route_count != 0U)
        {
            return false;
        }
    }
    else if ((cmd->role != CMD_NODE_ROLE_STATION) &&
             (cmd->role != CMD_NODE_ROLE_VEHICLE))
    {
        return false;
    }

    cmd_writer_t w;
    writer_init(&w, buffer, buffer_size);
    writer_u32(&w, cmd->config_version);
    writer_u8(&w, cmd->role);
    writer_u8(&w, cmd->route_count);
    for (uint8_t i = 0; i < cmd->route_count; i++)
    {
        writer_u16(&w, cmd->routes[i].route_id);
        writer_str(&w, cmd->routes[i].name, ROUTE_NAME_MAX_LEN);
    }
    if (!w.ok)
    {
        return false;
    }
    *out_len = w.pos;
    return true;
}

static bool decode_cfg_data(const uint8_t *buffer, size_t length,
                            CommandParam_t *param)
{
    if (!buffer || !param || (length < 6U))
    {
        return false;
    }
    Command_CfgData_t *cmd = &param->cfg_data;

    cmd_reader_t r;
    reader_init(&r, buffer, length);
    cmd->config_version = reader_u32(&r);
    cmd->role = reader_u8(&r);
    cmd->route_count = reader_u8(&r);
    if (!r.ok || (cmd->route_count > CMD_MAX_ROUTES))
    {
        return false;
    }
    if (cmd->role == CMD_NODE_ROLE_UNKNOWN)
    {
        if (cmd->route_count != 0U)
        {
            return false;
        }
    }
    else if ((cmd->role != CMD_NODE_ROLE_STATION) &&
             (cmd->role != CMD_NODE_ROLE_VEHICLE))
    {
        return false;
    }
    for (uint8_t i = 0; i < cmd->route_count; i++)
    {
        cmd->routes[i].route_id = reader_u16(&r);
        reader_str(&r, cmd->routes[i].name, ROUTE_NAME_MAX_LEN);
        if (!r.ok)
        {
            return false;
        }
    }
    return r.ok && (r.pos == length);
}

/* ======================== COUNTS_REPORT ======================== */

static bool encode_counts_report(const CommandParam_t *param, uint8_t *buffer,
                                 size_t buffer_size, size_t *out_len)
{
    if (!param || !buffer || !out_len)
    {
        return false;
    }
    const Command_CountsReport_t *cmd = &param->counts_report;
    if (cmd->count > CMD_MAX_ROUTES)
    {
        return false;
    }

    cmd_writer_t w;
    writer_init(&w, buffer, buffer_size);
    writer_u8(&w, cmd->dir);
    writer_u8(&w, cmd->count);
    encode_count_items(&w, cmd->count, cmd->items);
    if (!w.ok)
    {
        return false;
    }
    *out_len = w.pos;
    return true;
}

static bool decode_counts_report(const uint8_t *buffer, size_t length,
                                 CommandParam_t *param)
{
    if (!buffer || !param || (length < 2U))
    {
        return false;
    }
    Command_CountsReport_t *cmd = &param->counts_report;

    cmd_reader_t r;
    reader_init(&r, buffer, length);
    cmd->dir = reader_u8(&r);
    cmd->count = reader_u8(&r);
    if (!r.ok || (cmd->count > CMD_MAX_ROUTES))
    {
        return false;
    }
    return decode_count_items(&r, cmd->count, cmd->items) &&
           r.ok && (r.pos == length);
}

/* ======================== COUNTS_UPDATE ======================== */

static bool encode_counts_update(const CommandParam_t *param, uint8_t *buffer,
                                 size_t buffer_size, size_t *out_len)
{
    if (!param || !buffer || !out_len)
    {
        return false;
    }
    const Command_CountsUpdate_t *cmd = &param->counts_update;
    if (cmd->count > CMD_MAX_ROUTES)
    {
        return false;
    }

    cmd_writer_t w;
    writer_init(&w, buffer, buffer_size);
    writer_u32(&w, cmd->config_version);
    writer_u8(&w, cmd->dir);
    writer_u8(&w, cmd->online);
    writer_u8(&w, cmd->count);
    encode_count_items(&w, cmd->count, cmd->items);
    if (!w.ok)
    {
        return false;
    }
    *out_len = w.pos;
    return true;
}

static bool decode_counts_update(const uint8_t *buffer, size_t length,
                                 CommandParam_t *param)
{
    if (!buffer || !param || (length < 7U))
    {
        return false;
    }
    Command_CountsUpdate_t *cmd = &param->counts_update;

    cmd_reader_t r;
    reader_init(&r, buffer, length);
    cmd->config_version = reader_u32(&r);
    cmd->dir = reader_u8(&r);
    cmd->online = reader_u8(&r);
    cmd->count = reader_u8(&r);
    if (!r.ok || (cmd->count > CMD_MAX_ROUTES))
    {
        return false;
    }
    return decode_count_items(&r, cmd->count, cmd->items) &&
           r.ok && (r.pos == length);
}

/* ======================== CLEAR ======================== */

static bool encode_clear(const CommandParam_t *param, uint8_t *buffer,
                         size_t buffer_size, size_t *out_len)
{
    if (!param || !buffer || !out_len)
    {
        return false;
    }
    cmd_writer_t w;
    writer_init(&w, buffer, buffer_size);
    writer_u16(&w, param->clear.route_id);
    if (!w.ok)
    {
        return false;
    }
    *out_len = w.pos;
    return true;
}

static bool decode_clear(const uint8_t *buffer, size_t length,
                         CommandParam_t *param)
{
    if (!buffer || !param || (length != 2U))
    {
        return false;
    }
    cmd_reader_t r;
    reader_init(&r, buffer, length);
    param->clear.route_id = reader_u16(&r);
    return r.ok && (r.pos == length);
}

/* ======================== NET_STATUS ======================== */

static bool encode_net_status(const CommandParam_t *param, uint8_t *buffer,
                              size_t buffer_size, size_t *out_len)
{
    if (!param || !buffer || !out_len)
    {
        return false;
    }
    const Command_NetStatus_t *cmd = &param->net_status;

    cmd_writer_t w;
    writer_init(&w, buffer, buffer_size);
    writer_u8(&w, cmd->state);
    writer_u16(&w, cmd->station_id);
    writer_u8(&w, (uint8_t)cmd->rssi);
    writer_u8(&w, cmd->online);
    if (!w.ok)
    {
        return false;
    }
    *out_len = w.pos;
    return true;
}

static bool decode_net_status(const uint8_t *buffer, size_t length,
                              CommandParam_t *param)
{
    if (!buffer || !param || (length != 5U))
    {
        return false;
    }
    Command_NetStatus_t *cmd = &param->net_status;

    cmd_reader_t r;
    reader_init(&r, buffer, length);
    cmd->state = reader_u8(&r);
    cmd->station_id = reader_u16(&r);
    cmd->rssi = (int8_t)reader_u8(&r);
    cmd->online = reader_u8(&r);
    return r.ok && (r.pos == length);
}

/* ======================== TIME_SET ======================== */

static bool encode_time_set(const CommandParam_t *param, uint8_t *buffer,
                            size_t buffer_size, size_t *out_len)
{
    if (!param || !buffer || !out_len)
    {
        return false;
    }
    const Command_TimeSet_t *cmd = &param->time_set;

    cmd_writer_t w;
    writer_init(&w, buffer, buffer_size);
    writer_u16(&w, cmd->year);
    writer_u8(&w, cmd->month);
    writer_u8(&w, cmd->day);
    writer_u8(&w, cmd->hour);
    writer_u8(&w, cmd->minute);
    writer_u8(&w, cmd->second);
    if (!w.ok)
    {
        return false;
    }
    *out_len = w.pos;
    return true;
}

static bool decode_time_set(const uint8_t *buffer, size_t length,
                            CommandParam_t *param)
{
    if (!buffer || !param || (length != 7U))
    {
        return false;
    }
    Command_TimeSet_t *cmd = &param->time_set;

    cmd_reader_t r;
    reader_init(&r, buffer, length);
    cmd->year = reader_u16(&r);
    cmd->month = reader_u8(&r);
    cmd->day = reader_u8(&r);
    cmd->hour = reader_u8(&r);
    cmd->minute = reader_u8(&r);
    cmd->second = reader_u8(&r);
    return r.ok && (r.pos == length);
}

/* ======================== codec 分派表 ======================== */

typedef struct
{
    CommandType_t   type;
    CommandEncodeFn_t encode;
    CommandDecodeFn_t decode;
} CommandCodec_t;

static const CommandCodec_t s_codecs[] =
{
    { CMD_CFG_GET,        encode_empty,         decode_empty         },
    { CMD_CFG_DATA,       encode_cfg_data,      decode_cfg_data      },
    { CMD_COUNTS_REPORT,  encode_counts_report, decode_counts_report },
    { CMD_COUNTS_UPDATE,  encode_counts_update, decode_counts_update },
    { CMD_CLEAR_REQ,      encode_clear,         decode_clear         },
    { CMD_CLEAR_FORWARD,  encode_clear,         decode_clear         },
    { CMD_CLEAR_DONE,     encode_clear,         decode_clear         },
    { CMD_NET_STATUS,     encode_net_status,    decode_net_status    },
    { CMD_LINK_HEARTBEAT, encode_empty,         decode_empty         },
    { CMD_LINK_SYN,       encode_empty,         decode_empty         },
    { CMD_LINK_SYN_ACK,   encode_empty,         decode_empty         },
    { CMD_LINK_ACK,       encode_empty,         decode_empty         },
    { CMD_TIME_SET,       encode_time_set,      decode_time_set      },
};

static const CommandCodec_t *command_find_codec(CommandType_t type)
{
    for (size_t i = 0U; i < (sizeof(s_codecs) / sizeof(s_codecs[0])); i++)
    {
        if (s_codecs[i].type == type)
        {
            return &s_codecs[i];
        }
    }
    return NULL;
}

bool Command_Encode(CommandType_t type, const CommandParam_t *param,
                    uint8_t *buffer, size_t buffer_size, size_t *out_len)
{
    if (!out_len)
    {
        return false;
    }
    const CommandCodec_t *codec = command_find_codec(type);
    if (!codec)
    {
        return false;
    }
    return codec->encode(param, buffer, buffer_size, out_len);
}

bool Command_Decode(CommandType_t type, const uint8_t *buffer, size_t length,
                    CommandParam_t *param)
{
    if (!param)
    {
        return false;
    }
    memset(param, 0, sizeof(*param));
    const CommandCodec_t *codec = command_find_codec(type);
    if (!codec)
    {
        return false;
    }
    return codec->decode(buffer, length, param);
}
