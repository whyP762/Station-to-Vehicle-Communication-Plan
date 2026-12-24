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

/* ======================== 人数条目公共编解码 ======================== */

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

/* ======================== CFG_DATA ======================== */

size_t Command_CfgData_Encode(const Command_CfgData_t *cmd,
                              uint8_t *buffer, size_t buffer_size)
{
    if (!cmd || !buffer || (cmd->route_count > CMD_MAX_ROUTES))
    {
        return 0;
    }

    if ((cmd->role != CMD_NODE_ROLE_STATION) &&
        (cmd->role != CMD_NODE_ROLE_VEHICLE))
    {
        return 0;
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
    return w.ok ? w.pos : 0;
}

bool Command_CfgData_Decode(const uint8_t *buffer, size_t length,
                            Command_CfgData_t *cmd)
{
    if (!buffer || !cmd || (length < 6U))
    {
        return false;
    }

    cmd_reader_t r;
    reader_init(&r, buffer, length);
    memset(cmd, 0, sizeof(*cmd));
    cmd->config_version = reader_u32(&r);
    cmd->role = reader_u8(&r);
    cmd->route_count = reader_u8(&r);
    if (!r.ok || (cmd->route_count > CMD_MAX_ROUTES) ||
        ((cmd->role != CMD_NODE_ROLE_STATION) &&
         (cmd->role != CMD_NODE_ROLE_VEHICLE)))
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

size_t Command_CountsReport_Encode(const Command_CountsReport_t *cmd,
                                   uint8_t *buffer, size_t buffer_size)
{
    if (!cmd || !buffer || (cmd->count > CMD_MAX_ROUTES))
    {
        return 0;
    }

    cmd_writer_t w;
    writer_init(&w, buffer, buffer_size);
    writer_u8(&w, cmd->count);
    encode_count_items(&w, cmd->count, cmd->items);
    return w.ok ? w.pos : 0;
}

bool Command_CountsReport_Decode(const uint8_t *buffer, size_t length,
                                 Command_CountsReport_t *cmd)
{
    if (!buffer || !cmd || (length < 1U))
    {
        return false;
    }

    cmd_reader_t r;
    reader_init(&r, buffer, length);
    memset(cmd, 0, sizeof(*cmd));
    cmd->count = reader_u8(&r);
    if (!r.ok || (cmd->count > CMD_MAX_ROUTES))
    {
        return false;
    }
    return decode_count_items(&r, cmd->count, cmd->items) &&
           r.ok && (r.pos == length);
}

/* ======================== COUNTS_UPDATE ======================== */

size_t Command_CountsUpdate_Encode(const Command_CountsUpdate_t *cmd,
                                   uint8_t *buffer, size_t buffer_size)
{
    if (!cmd || !buffer || (cmd->count > CMD_MAX_ROUTES))
    {
        return 0;
    }

    cmd_writer_t w;
    writer_init(&w, buffer, buffer_size);
    writer_u32(&w, cmd->config_version);
    writer_u8(&w, cmd->dir);
    writer_u8(&w, cmd->online);
    writer_u8(&w, cmd->count);
    encode_count_items(&w, cmd->count, cmd->items);
    return w.ok ? w.pos : 0;
}

bool Command_CountsUpdate_Decode(const uint8_t *buffer, size_t length,
                                 Command_CountsUpdate_t *cmd)
{
    if (!buffer || !cmd || (length < 7U))
    {
        return false;
    }

    cmd_reader_t r;
    reader_init(&r, buffer, length);
    memset(cmd, 0, sizeof(*cmd));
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

size_t Command_Clear_Encode(const Command_Clear_t *cmd,
                            uint8_t *buffer, size_t buffer_size)
{
    if (!cmd || !buffer)
    {
        return 0;
    }
    cmd_writer_t w;
    writer_init(&w, buffer, buffer_size);
    writer_u16(&w, cmd->route_id);
    return w.ok ? w.pos : 0;
}

bool Command_Clear_Decode(const uint8_t *buffer, size_t length,
                          Command_Clear_t *cmd)
{
    if (!buffer || !cmd || (length != 2U))
    {
        return false;
    }
    cmd_reader_t r;
    reader_init(&r, buffer, length);
    cmd->route_id = reader_u16(&r);
    return r.ok && (r.pos == length);
}

/* ======================== NET_STATUS ======================== */

size_t Command_NetStatus_Encode(const Command_NetStatus_t *cmd,
                                uint8_t *buffer, size_t buffer_size)
{
    if (!cmd || !buffer)
    {
        return 0;
    }
    cmd_writer_t w;
    writer_init(&w, buffer, buffer_size);
    writer_u8(&w, cmd->state);
    writer_u16(&w, cmd->station_id);
    writer_u8(&w, (uint8_t)cmd->rssi);
    writer_u8(&w, cmd->online);
    return w.ok ? w.pos : 0;
}

bool Command_NetStatus_Decode(const uint8_t *buffer, size_t length,
                              Command_NetStatus_t *cmd)
{
    if (!buffer || !cmd || (length != 5U))
    {
        return false;
    }
    cmd_reader_t r;
    reader_init(&r, buffer, length);
    cmd->state = reader_u8(&r);
    cmd->station_id = reader_u16(&r);
    cmd->rssi = (int8_t)reader_u8(&r);
    cmd->online = reader_u8(&r);
    return r.ok && (r.pos == length);
}

/* ======================== TIME_SET ======================== */

size_t Command_TimeSet_Encode(const Command_TimeSet_t *cmd,
                              uint8_t *buffer, size_t buffer_size)
{
    if (!cmd || !buffer)
    {
        return 0;
    }
    cmd_writer_t w;
    writer_init(&w, buffer, buffer_size);
    writer_u16(&w, cmd->year);
    writer_u8(&w, cmd->month);
    writer_u8(&w, cmd->day);
    writer_u8(&w, cmd->hour);
    writer_u8(&w, cmd->minute);
    writer_u8(&w, cmd->second);
    return w.ok ? w.pos : 0;
}

bool Command_TimeSet_Decode(const uint8_t *buffer, size_t length,
                            Command_TimeSet_t *cmd)
{
    if (!buffer || !cmd || (length != 7U))
    {
        return false;
    }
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
