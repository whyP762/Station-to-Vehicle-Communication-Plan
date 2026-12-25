#include "Route_type.h"

/* ======================== 内部工具函数 ======================== */

static bool route_direction_valid(Station_Direction_t direction)
{
    return (direction == STATION_DIR_FORWARD) ||
           (direction == STATION_DIR_REVERSE);
}

static Route_Node_t *route_list_find_mutable(Route_List_t *list, Route_ID_t id,
                                             uint8_t *out_index)
{
    if (!list || !list->isInited || (id == ROUTE_ID_INVALID))
    {
        return NULL;
    }

    for (size_t i = 0; i < ROUTE_LIST_MAX_COUNT; i++)
    {
        if (list->node[i].isValid && list->node[i].id == id)
        {
            if (out_index)
            {
                *out_index = (uint8_t)i;
            }
            return &list->node[i];
        }
    }
    return NULL;
}

/* ======================== 路线列表 ======================== */

bool Route_List_Init(Route_List_t *list)
{
    if (!list)
    {
        return false;
    }
    memset(list, 0, sizeof(Route_List_t));
    list->head_index = ROUTE_INDEX_NULL;
    list->tail_index = ROUTE_INDEX_NULL;
    list->isInited = true;
    list->count = 0;
    return true;
}

Route_Node_t *Route_List_Add(Route_List_t *list, Route_ID_t id, const char *name)
{
    if (!list || !list->isInited || (id == ROUTE_ID_INVALID))
    {
        return NULL;
    }

    ENTER_CRITICAL_SECTION();

    if (list->count >= ROUTE_LIST_MAX_COUNT)
    {
        EXIT_CRITICAL_SECTION();
        return NULL;
    }
    if (route_list_find_mutable(list, id, NULL))
    {
        EXIT_CRITICAL_SECTION();
        return NULL;
    }

    size_t slot = 0;
    while (slot < ROUTE_LIST_MAX_COUNT && list->node[slot].isValid)
    {
        slot++;
    }
    if (slot >= ROUTE_LIST_MAX_COUNT)
    {
        EXIT_CRITICAL_SECTION();
        return NULL;
    }

    const uint8_t new_index = (uint8_t)slot;
    Route_Node_t *route = &list->node[new_index];
    memset(route, 0, sizeof(*route));

    route->id = id;
    if (name != NULL)
    {
        strncpy(route->name, name, ROUTE_NAME_MAX_LEN - 1U);
        route->name[ROUTE_NAME_MAX_LEN - 1U] = '\0';
    }
    route->isValid = true;
    route->prev_index = list->tail_index;
    route->next_index = ROUTE_INDEX_NULL;
    Station_List_Init(&route->stations[STATION_DIR_FORWARD]);
    Station_List_Init(&route->stations[STATION_DIR_REVERSE]);

    if (list->tail_index == ROUTE_INDEX_NULL)
    {
        list->head_index = new_index;
        list->tail_index = new_index;
    }
    else
    {
        list->node[list->tail_index].next_index = new_index;
        list->tail_index = new_index;
    }
    list->count++;

    EXIT_CRITICAL_SECTION();
    return route;
}

bool Route_List_Remove(Route_List_t *list, Route_ID_t id)
{
    if (!list || !list->isInited || (id == ROUTE_ID_INVALID))
    {
        return false;
    }

    ENTER_CRITICAL_SECTION();

    for (size_t i = 0; i < ROUTE_LIST_MAX_COUNT; i++)
    {
        if (list->node[i].isValid && list->node[i].id == id)
        {
            const uint8_t prev = list->node[i].prev_index;
            const uint8_t next = list->node[i].next_index;

            if (prev != ROUTE_INDEX_NULL)
            {
                list->node[prev].next_index = next;
            }
            else
            {
                list->head_index = next;
            }

            if (next != ROUTE_INDEX_NULL)
            {
                list->node[next].prev_index = prev;
            }
            else
            {
                list->tail_index = prev;
            }

            memset(&list->node[i], 0, sizeof(Route_Node_t));
            list->node[i].isValid = false;
            list->node[i].id = ROUTE_ID_INVALID;
            list->node[i].prev_index = ROUTE_INDEX_NULL;
            list->node[i].next_index = ROUTE_INDEX_NULL;
            list->count--;

            EXIT_CRITICAL_SECTION();
            return true;
        }
    }

    EXIT_CRITICAL_SECTION();
    return false;
}

size_t Route_List_GetCount(const Route_List_t *list)
{
    if (!list || !list->isInited)
    {
        return 0;
    }
    return list->count;
}

Route_Node_t *Route_List_Find(Route_List_t *list, Route_ID_t id)
{
    return route_list_find_mutable(list, id, NULL);
}

const Route_Node_t *Route_List_FindConst(const Route_List_t *list, Route_ID_t id)
{
    if (!list || !list->isInited || (id == ROUTE_ID_INVALID))
    {
        return NULL;
    }

    for (size_t i = 0; i < ROUTE_LIST_MAX_COUNT; i++)
    {
        if (list->node[i].isValid && list->node[i].id == id)
        {
            return &list->node[i];
        }
    }
    return NULL;
}

bool Route_List_ContainsStation(const Route_List_t *list,
                                Route_ID_t route_id,
                                Station_ID_t station_id)
{
    const Route_Node_t *route = Route_List_FindConst(list, route_id);
    if (!route)
    {
        return false;
    }
    return Route_HasStation(route, station_id);
}

void Route_List_ForEach(const Route_List_t *list, void (*callback)(const Route_Node_t *route))
{
    if (!list || !list->isInited || !callback)
    {
        return;
    }
    uint8_t cur = list->head_index;
    size_t steps = 0;
    while ((cur != ROUTE_INDEX_NULL) &&
           (cur < ROUTE_LIST_MAX_COUNT) &&
           (steps < list->count))
    {
        if (!list->node[cur].isValid)
        {
            break;
        }
        callback(&list->node[cur]);
        cur = list->node[cur].next_index;
        steps++;
    }
}

void Route_List_ForEachReverse(const Route_List_t *list, void (*callback)(const Route_Node_t *route))
{
    if (!list || !list->isInited || !callback)
    {
        return;
    }
    uint8_t cur = list->tail_index;
    size_t steps = 0;
    while ((cur != ROUTE_INDEX_NULL) &&
           (cur < ROUTE_LIST_MAX_COUNT) &&
           (steps < list->count))
    {
        if (!list->node[cur].isValid)
        {
            break;
        }
        callback(&list->node[cur]);
        cur = list->node[cur].prev_index;
        steps++;
    }
}

/* ======================== 路线站点序列 ======================== */

Station_List_t *Route_GetStations(Route_Node_t *route,
                                  Station_Direction_t direction)
{
    if (!route || !route->isValid || !route_direction_valid(direction))
    {
        return NULL;
    }
    return &route->stations[direction];
}

const Station_List_t *Route_GetStationsConst(const Route_Node_t *route,
                                             Station_Direction_t direction)
{
    if (!route || !route->isValid || !route_direction_valid(direction))
    {
        return NULL;
    }
    return &route->stations[direction];
}

bool Route_Station_Append(Route_Node_t *route,
                          Station_Direction_t direction,
                          const Station_Node_t *station)
{
    if (!route || !route->isValid || !route_direction_valid(direction))
    {
        return false;
    }
    return Station_List_Add(&route->stations[direction], station);
}

bool Route_Station_InsertAfterIndex(Route_Node_t *route,
                                    Station_Direction_t direction,
                                    Station_Index_t target_index,
                                    const Station_Node_t *station)
{
    if (!route || !route->isValid || !route_direction_valid(direction))
    {
        return false;
    }
    return Station_List_InsertAfterIndex(&route->stations[direction],
                                         target_index, station);
}

bool Route_Station_InsertBeforeIndex(Route_Node_t *route,
                                     Station_Direction_t direction,
                                     Station_Index_t target_index,
                                     const Station_Node_t *station)
{
    if (!route || !route->isValid || !route_direction_valid(direction))
    {
        return false;
    }
    return Station_List_InsertBeforeIndex(&route->stations[direction],
                                          target_index, station);
}

bool Route_Station_RemoveAt(Route_Node_t *route,
                            Station_Direction_t direction,
                            Station_Index_t index)
{
    if (!route || !route->isValid || !route_direction_valid(direction))
    {
        return false;
    }
    return Station_List_RemoveAt(&route->stations[direction], index);
}

bool Route_FindStationFirst(const Route_Node_t *route,
                            Station_Direction_t direction,
                            Station_ID_t station_id,
                            Station_Index_t *out_index)
{
    if (!route || !route->isValid || !route_direction_valid(direction))
    {
        return false;
    }
    return Station_List_FindFirst(&route->stations[direction],
                                  station_id, out_index);
}

bool Route_HasStation(const Route_Node_t *route, Station_ID_t station_id)
{
    if (!route || !route->isValid)
    {
        return false;
    }
    return Station_List_Contains(&route->stations[STATION_DIR_FORWARD],
                                 station_id) ||
           Station_List_Contains(&route->stations[STATION_DIR_REVERSE],
                                 station_id);
}

size_t Route_GetStationCount(const Route_Node_t *route,
                             Station_Direction_t direction)
{
    if (!route || !route->isValid || !route_direction_valid(direction))
    {
        return 0;
    }
    return Station_List_GetCount(&route->stations[direction]);
}

const Station_Node_t *Route_GetStation(const Route_Node_t *route,
                                       Station_Direction_t direction,
                                       Station_Index_t index)
{
    if (!route || !route->isValid || !route_direction_valid(direction))
    {
        return NULL;
    }
    return Station_List_GetNode(&route->stations[direction], index);
}

bool Route_GetNeighborByIndex(const Route_Node_t *route,
                              Station_Direction_t direction,
                              Station_Index_t current_index,
                              Station_Index_t *neighbor_index)
{
    if (!route || !route->isValid || !route_direction_valid(direction))
    {
        return false;
    }
    /* 方向表本身已经按行驶顺序排列，下一站固定走表内 next */
    return Station_List_GetNeighbor(&route->stations[direction],
                                    current_index,
                                    STATION_DIR_FORWARD,
                                    neighbor_index);
}
