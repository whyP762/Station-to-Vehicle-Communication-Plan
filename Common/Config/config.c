#include "config.h"
#include "crc32.h"
#include <string.h>

/* ======================== 字节读写工具 ======================== */

typedef struct
{
    uint8_t *data;
    size_t capacity;
    size_t pos;
    bool ok;
} config_writer_t;

typedef struct
{
    const uint8_t *data;
    size_t length;
    size_t pos;
    bool ok;
} config_reader_t;

static void writer_init(config_writer_t *w, uint8_t *buffer, size_t buffer_size)
{
    w->data = buffer;
    w->capacity = buffer_size;
    w->pos = 0;
    w->ok = (buffer != NULL);
}

static void writer_put_u8(config_writer_t *w, uint8_t value)
{
    if (!w->ok || (w->pos + 1U > w->capacity))
    {
        w->ok = false;
        return;
    }
    w->data[w->pos++] = value;
}

static void writer_put_u16(config_writer_t *w, uint16_t value)
{
    if (!w->ok || (w->pos + 2U > w->capacity))
    {
        w->ok = false;
        return;
    }
    w->data[w->pos++] = (uint8_t)((value >> 8) & 0xFFU);
    w->data[w->pos++] = (uint8_t)(value & 0xFFU);
}

static void writer_put_u32(config_writer_t *w, uint32_t value)
{
    if (!w->ok || (w->pos + 4U > w->capacity))
    {
        w->ok = false;
        return;
    }
    w->data[w->pos++] = (uint8_t)((value >> 24) & 0xFFU);
    w->data[w->pos++] = (uint8_t)((value >> 16) & 0xFFU);
    w->data[w->pos++] = (uint8_t)((value >> 8) & 0xFFU);
    w->data[w->pos++] = (uint8_t)(value & 0xFFU);
}

static void writer_put_bytes(config_writer_t *w, const uint8_t *bytes, size_t length)
{
    if (!w->ok || (bytes == NULL && length > 0U) || (w->pos + length > w->capacity))
    {
        w->ok = false;
        return;
    }
    if (length > 0U)
    {
        memcpy(w->data + w->pos, bytes, length);
        w->pos += length;
    }
}

static size_t config_str_len(const char *str, size_t max_len)
{
    size_t len = 0;
    if (!str || (max_len == 0U))
    {
        return 0;
    }
    while ((len < max_len) && (str[len] != '\0'))
    {
        len++;
    }
    return len;
}

static void writer_put_str(config_writer_t *w, const char *str, size_t max_len)
{
    size_t len = config_str_len(str, max_len);
    if (len >= max_len)
    {
        len = (max_len > 0U) ? (max_len - 1U) : 0U;
    }
    if (len > 255U)
    {
        len = 255U;
    }
    writer_put_u8(w, (uint8_t)len);
    writer_put_bytes(w, (const uint8_t *)str, len);
}

static void reader_init(config_reader_t *r, const uint8_t *buffer, size_t length)
{
    r->data = buffer;
    r->length = length;
    r->pos = 0;
    r->ok = (buffer != NULL);
}

static uint8_t reader_get_u8(config_reader_t *r)
{
    if (!r->ok || (r->pos + 1U > r->length))
    {
        r->ok = false;
        return 0;
    }
    return r->data[r->pos++];
}

static uint16_t reader_get_u16(config_reader_t *r)
{
    if (!r->ok || (r->pos + 2U > r->length))
    {
        r->ok = false;
        return 0;
    }
    uint16_t value = ((uint16_t)r->data[r->pos] << 8) |
                     (uint16_t)r->data[r->pos + 1U];
    r->pos += 2U;
    return value;
}

static uint32_t reader_get_u32(config_reader_t *r)
{
    if (!r->ok || (r->pos + 4U > r->length))
    {
        r->ok = false;
        return 0;
    }
    uint32_t value = ((uint32_t)r->data[r->pos] << 24) |
                     ((uint32_t)r->data[r->pos + 1U] << 16) |
                     ((uint32_t)r->data[r->pos + 2U] << 8) |
                     (uint32_t)r->data[r->pos + 3U];
    r->pos += 4U;
    return value;
}

static void reader_get_str(config_reader_t *r, char *dst, size_t dst_size)
{
    if (!r->ok || !dst || (dst_size == 0U))
    {
        r->ok = false;
        return;
    }
    uint8_t len = reader_get_u8(r);
    if (!r->ok || (len >= dst_size) || (r->pos + len > r->length))
    {
        r->ok = false;
        return;
    }
    memcpy(dst, r->data + r->pos, len);
    dst[len] = '\0';
    r->pos += len;
}

static uint32_t config_read_u32_be(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) |
           ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  |
           (uint32_t)p[3];
}

/* ======================== 配置校验 ======================== */

static bool config_station_sequence_valid(const Station_List_t *stations)
{
    if (!stations || !stations->isInited ||
        (stations->count > STATION_NODE_MAX_COUNT))
    {
        return false;
    }
    if (stations->count == 0U)
    {
        return (stations->head_index == STATION_NEXT_INDEX_NULL) &&
               (stations->tail_index == STATION_NEXT_INDEX_NULL);
    }

    Station_Index_t cur = stations->head_index;
    size_t steps = 0;
    while ((cur != STATION_NEXT_INDEX_NULL) &&
           (cur < STATION_NODE_MAX_COUNT) &&
           (steps < stations->count))
    {
        const Station_Node_t *station = &stations->node[cur];
        if (!station->isValid || (station->id == STATION_ID_INVALID))
        {
            return false;
        }
        cur = station->next_index;
        steps++;
    }
    if (steps != stations->count)
    {
        return false;
    }
    if ((stations->tail_index >= STATION_NODE_MAX_COUNT) ||
        !stations->node[stations->tail_index].isValid)
    {
        return false;
    }
    return true;
}

static bool config_route_stations_valid(const Route_Node_t *route)
{
    if (!route || !route->isValid)
    {
        return false;
    }
    return config_station_sequence_valid(&route->stations[STATION_DIR_FORWARD]) &&
           config_station_sequence_valid(&route->stations[STATION_DIR_REVERSE]);
}


bool Config_Validate(const Route_List_t *routes)
{
    if (!routes || !routes->isInited ||
        (routes->count > ROUTE_LIST_MAX_COUNT))
    {
        return false;
    }

    /* 校验路线ID唯一、路线链表完整、每条路线内部站点序列有效 */
    size_t route_visited = 0;
    for (size_t i = 0; i < ROUTE_LIST_MAX_COUNT; i++)
    {
        const Route_Node_t *route = &routes->node[i];
        if (!route->isValid)
        {
            continue;
        }
        if (route->id == ROUTE_ID_INVALID)
        {
            return false;
        }
        for (size_t j = i + 1U; j < ROUTE_LIST_MAX_COUNT; j++)
        {
            if (routes->node[j].isValid && (routes->node[j].id == route->id))
            {
                return false;
            }
        }
        if (!config_route_stations_valid(route))
        {
            return false;
        }
        route_visited++;
    }
    if (route_visited != routes->count)
    {
        return false;
    }

    /* 校验路线链表从 head 出发能够遍历完整 */
    uint8_t cur = routes->head_index;
    size_t steps = 0;
    while ((cur != ROUTE_INDEX_NULL) &&
           (cur < ROUTE_LIST_MAX_COUNT) &&
           (steps < routes->count))
    {
        if (!routes->node[cur].isValid)
        {
            return false;
        }
        cur = routes->node[cur].next_index;
        steps++;
    }
    if (steps != routes->count)
    {
        return false;
    }
    return true;
}

bool Config_BuildStationView(const Route_List_t *routes,
                             Station_ID_t station_id,
                             uint32_t config_version,
                             Command_CfgData_t *out)
{
    if (!out)
    {
        return false;
    }
    memset(out, 0, sizeof(*out));

    if (!routes || !routes->isInited ||
        (station_id == STATION_ID_INVALID) ||
        !Config_Validate(routes))
    {
        return false;
    }

    out->config_version = config_version;
    out->role = CMD_NODE_ROLE_STATION;
    out->route_count = 0U;

    uint8_t route_index = routes->head_index;
    size_t steps = 0;
    while ((route_index != ROUTE_INDEX_NULL) &&
           (route_index < ROUTE_LIST_MAX_COUNT) &&
           (steps < routes->count))
    {
        const Route_Node_t *route = &routes->node[route_index];
        if (!route->isValid)
        {
            memset(out, 0, sizeof(*out));
            return false;
        }

        if (Route_HasStation(route, station_id))
        {
            if (out->route_count >= CMD_MAX_ROUTES)
            {
                memset(out, 0, sizeof(*out));
                return false;
            }
            Command_CfgRoute_t *dst = &out->routes[out->route_count];
            dst->route_id = route->id;
            strncpy(dst->name, route->name, sizeof(dst->name) - 1U);
            dst->name[sizeof(dst->name) - 1U] = '\0';
            out->route_count++;
        }

        route_index = route->next_index;
        steps++;
    }

    if (steps != routes->count)
    {
        memset(out, 0, sizeof(*out));
        return false;
    }
    return true;
}

/* ======================== 序列化 ======================== */

#define WRITE_STATION_U16(name, tag)             \
    do {                                         \
        writer_put_u16(&w, station->name);       \
    } while (0);
#define WRITE_STATION_STR(name, max_len, tag)             \
    do {                                                  \
        writer_put_str(&w, station->name, max_len);       \
    } while (0);

#define WRITE_ROUTE_U16(name, tag)           \
    do {                                     \
        writer_put_u16(&w, route->name);     \
    } while (0);
#define WRITE_ROUTE_STR(name, max_len, tag)       \
    do {                                          \
        writer_put_str(&w, route->name, max_len); \
    } while (0);

size_t Config_Serialize(const Route_List_t *routes,
                        uint32_t config_version,
                        uint8_t *buffer,
                        size_t buffer_size)
{
    if (!buffer || (buffer_size == 0U) || !Config_Validate(routes))
    {
        return 0;
    }

    config_writer_t w;
    writer_init(&w, buffer, buffer_size);

    writer_put_u16(&w, CONFIG_MAGIC);
    writer_put_u8(&w, CONFIG_FORMAT_VERSION);
    writer_put_u32(&w, config_version);
    writer_put_u8(&w, (uint8_t)routes->count);

    uint8_t route_index = routes->head_index;
    size_t route_steps = 0;
    while ((route_index != ROUTE_INDEX_NULL) &&
           (route_index < ROUTE_LIST_MAX_COUNT) &&
           (route_steps < routes->count))
    {
        const Route_Node_t *route = &routes->node[route_index];
        if (!route->isValid)
        {
            return 0;
        }
        ROUTE_CONFIG_FIELDS(WRITE_ROUTE_U16, WRITE_ROUTE_STR)
        for (uint8_t d = 0U; d < 2U; d++)
        {
            const Station_List_t *stations = &route->stations[d];
            writer_put_u8(&w, (uint8_t)stations->count);

            uint8_t station_index = stations->head_index;
            size_t station_steps = 0;
            while ((station_index != STATION_NEXT_INDEX_NULL) &&
                   (station_index < STATION_NODE_MAX_COUNT) &&
                   (station_steps < stations->count))
            {
                const Station_Node_t *station = &stations->node[station_index];
                if (!station->isValid)
                {
                    return 0;
                }
                STATION_CONFIG_FIELDS(WRITE_STATION_U16, WRITE_STATION_STR)
                station_index = station->next_index;
                station_steps++;
            }
            if (station_steps != stations->count)
            {
                return 0;
            }
        }
        route_index = route->next_index;
        route_steps++;
    }
    if (route_steps != routes->count)
    {
        return 0;
    }

    if (!w.ok)
    {
        return 0;
    }

    const uint32_t crc = crc32_calc(buffer, w.pos);
    writer_put_u32(&w, crc);
    if (!w.ok)
    {
        return 0;
    }
    return w.pos;
}

#undef WRITE_STATION_U16
#undef WRITE_STATION_STR
#undef WRITE_ROUTE_U16
#undef WRITE_ROUTE_STR

/* ======================== 反序列化 ======================== */

#define READ_STATION_U16(name, tag)               \
    do {                                          \
        station.name = reader_get_u16(r);         \
    } while (0);
#define READ_STATION_STR(name, max_len, tag)              \
    do {                                                  \
        reader_get_str(r, station.name, max_len);         \
    } while (0);

#define ROUTE_READ_U16(name, tag)             \
    do {                                      \
        route_id = reader_get_u16(r);         \
    } while (0);
#define ROUTE_READ_STR(name, max_len, tag)             \
    do {                                               \
        reader_get_str(r, route_name, max_len);        \
    } while (0);

bool Config_Deserialize(const uint8_t *buffer,
                        size_t length,
                        Route_List_t *routes,
                        uint32_t *out_version)
{
    if (!routes)
    {
        return false;
    }

    Route_List_Init(routes);
    if (out_version)
    {
        *out_version = 0;
    }

    if (!buffer || (length < 12U) ||
        (length > CONFIG_SERIALIZED_MAX_SIZE))
    {
        return false;
    }

    const size_t payload_length = length - 4U;
    const uint32_t expected_crc = config_read_u32_be(buffer + payload_length);
    if (crc32_calc(buffer, payload_length) != expected_crc)
    {
        return false;
    }

    config_reader_t reader;
    reader_init(&reader, buffer, payload_length);
    config_reader_t *r = &reader;

    const uint16_t magic = reader_get_u16(r);
    const uint8_t format_version = reader_get_u8(r);
    const uint32_t config_version = reader_get_u32(r);

    if (!r->ok || (magic != CONFIG_MAGIC) || (format_version != CONFIG_FORMAT_VERSION))
    {
        goto fail;
    }

    if (out_version)
    {
        *out_version = config_version;
    }

    const uint8_t route_count = reader_get_u8(r);
    if (!r->ok || (route_count > ROUTE_LIST_MAX_COUNT))
    {
        goto fail;
    }

    for (uint8_t i = 0; i < route_count; i++)
    {
        Route_ID_t route_id = ROUTE_ID_INVALID;
        char route_name[ROUTE_NAME_MAX_LEN];
        memset(route_name, 0, sizeof(route_name));

        ROUTE_CONFIG_FIELDS(ROUTE_READ_U16, ROUTE_READ_STR)

        Route_Node_t *route = Route_List_Add(routes, route_id, route_name);
        if (!route)
        {
            goto fail;
        }

        for (uint8_t d = 0U; d < 2U; d++)
        {
            const Station_Direction_t direction = (Station_Direction_t)d;
            const uint8_t station_count = reader_get_u8(r);
            if (!r->ok || (station_count > STATION_NODE_MAX_COUNT))
            {
                goto fail;
            }

            for (uint8_t j = 0; j < station_count; j++)
            {
                Station_Node_t station;
                memset(&station, 0, sizeof(station));
                STATION_CONFIG_FIELDS(READ_STATION_U16, READ_STATION_STR)
                if (!r->ok ||
                    !Route_Station_Append(route, direction, &station))
                {
                    goto fail;
                }
            }
        }
    }

    if (!r->ok || (r->pos != payload_length) || !Config_Validate(routes))
    {
        goto fail;
    }
    return true;

fail:
    Route_List_Init(routes);
    if (out_version)
    {
        *out_version = 0;
    }
    return false;
}

#undef READ_STATION_U16
#undef READ_STATION_STR
#undef ROUTE_READ_U16
#undef ROUTE_READ_STR
