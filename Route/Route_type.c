#include "Route_type.h"

/* ======================== 内部工具函数 ======================== */

static Route_Path_Node_t *path_find_node(Route_Path_t *path, Station_ID_t station_id,
                                         Route_Path_Index_t *out_index)
{
    if (!path || (station_id == STATION_ID_INVALID))
    {
        return NULL;
    }

    for (size_t i = 0; i < ROUTE_PATH_MAX_STATIONS; i++)
    {
        if (path->node[i].isValid && path->node[i].station_id == station_id)
        {
            if (out_index)
            {
                *out_index = (Route_Path_Index_t)i;
            }
            return &path->node[i];
        }
    }
    return NULL;
}

static bool path_contains(const Route_Path_t *path, Station_ID_t station_id)
{
    if (!path || (station_id == STATION_ID_INVALID))
    {
        return false;
    }

    for (size_t i = 0; i < ROUTE_PATH_MAX_STATIONS; i++)
    {
        if (path->node[i].isValid && path->node[i].station_id == station_id)
        {
            return true;
        }
    }
    return false;
}

static bool path_prepare_new_node(Route_Path_t *path, Station_ID_t station_id,
                                  Route_Path_Index_t *out_slot)
{
    if (!path || !out_slot || (station_id == STATION_ID_INVALID))
    {
        return false;
    }
    if (path->count >= ROUTE_PATH_MAX_STATIONS)
    {
        return false;
    }
    if (path_contains(path, station_id))
    {
        return false;
    }

    size_t slot = 0;
    while (slot < ROUTE_PATH_MAX_STATIONS && path->node[slot].isValid)
    {
        slot++;
    }
    if (slot >= ROUTE_PATH_MAX_STATIONS)
    {
        return false;
    }

    Route_Path_Index_t new_index = (Route_Path_Index_t)slot;
    path->node[new_index].station_id = station_id;
    path->node[new_index].prev_index = ROUTE_PATH_INDEX_NULL;
    path->node[new_index].next_index = ROUTE_PATH_INDEX_NULL;
    path->node[new_index].isValid = true;

    *out_slot = new_index;
    return true;
}

static bool path_find_index(const Route_Path_t *path, Station_ID_t station_id,
                            Route_Path_Index_t *out_index)
{
    if (!path || !out_index || (station_id == STATION_ID_INVALID))
    {
        return false;
    }

    for (size_t i = 0; i < ROUTE_PATH_MAX_STATIONS; i++)
    {
        if (path->node[i].isValid && path->node[i].station_id == station_id)
        {
            *out_index = (Route_Path_Index_t)i;
            return true;
        }
    }
    return false;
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

bool Route_List_Add(Route_List_t *list, Route_Node_t route)
{
    if (!list || !list->isInited || (route.id == ROUTE_ID_INVALID))
    {
        return false;
    }

    ENTER_CRITICAL_SECTION();

    if (list->count >= ROUTE_LIST_MAX_COUNT)
    {
        EXIT_CRITICAL_SECTION();
        return false;
    }
    if (route_list_find_mutable(list, route.id, NULL))
    {
        EXIT_CRITICAL_SECTION();
        return false;
    }

    size_t slot = 0;
    while (slot < ROUTE_LIST_MAX_COUNT && list->node[slot].isValid)
    {
        slot++;
    }
    if (slot >= ROUTE_LIST_MAX_COUNT)
    {
        EXIT_CRITICAL_SECTION();
        return false;
    }

    uint8_t new_index = (uint8_t)slot;
    list->node[new_index] = route;
    list->node[new_index].name[ROUTE_NAME_MAX_LEN - 1] = '\0';
    list->node[new_index].isValid = true;
    list->node[new_index].prev_index = list->tail_index;
    list->node[new_index].next_index = ROUTE_INDEX_NULL;

    /* 新添加的路线路径为空，后续通过Route_Path_*接口添加站点 */
    memset(&list->node[new_index].path, 0, sizeof(Route_Path_t));
    list->node[new_index].path.head_index = ROUTE_PATH_INDEX_NULL;
    list->node[new_index].path.tail_index = ROUTE_PATH_INDEX_NULL;
    list->node[new_index].path.count = 0;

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
    return true;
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
    return path_contains(&route->path, station_id);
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

/* ======================== 路线路径 ======================== */

size_t Route_Path_GetCount(const Route_Node_t *route)
{
    if (!route || !route->isValid)
    {
        return 0;
    }
    return route->path.count;
}

bool Route_Path_Append(Route_Node_t *route, Station_ID_t station_id)
{
    if (!route || !route->isValid || (station_id == STATION_ID_INVALID))
    {
        return false;
    }

    ENTER_CRITICAL_SECTION();

    Route_Path_Index_t new_index;
    if (!path_prepare_new_node(&route->path, station_id, &new_index))
    {
        EXIT_CRITICAL_SECTION();
        return false;
    }

    if (route->path.tail_index == ROUTE_PATH_INDEX_NULL)
    {
        route->path.head_index = new_index;
        route->path.tail_index = new_index;
    }
    else
    {
        route->path.node[new_index].prev_index = route->path.tail_index;
        route->path.node[route->path.tail_index].next_index = new_index;
        route->path.tail_index = new_index;
    }
    route->path.count++;

    EXIT_CRITICAL_SECTION();
    return true;
}

bool Route_Path_InsertAfter(Route_Node_t *route, Station_ID_t target_station_id,
                            Station_ID_t station_id)
{
    if (!route || !route->isValid || (target_station_id == STATION_ID_INVALID) ||
        (station_id == STATION_ID_INVALID))
    {
        return false;
    }

    ENTER_CRITICAL_SECTION();

    Route_Path_Index_t target_index;
    if (!path_find_index(&route->path, target_station_id, &target_index))
    {
        EXIT_CRITICAL_SECTION();
        return false;
    }

    Route_Path_Index_t new_index;
    if (!path_prepare_new_node(&route->path, station_id, &new_index))
    {
        EXIT_CRITICAL_SECTION();
        return false;
    }

    const Route_Path_Index_t next_index = route->path.node[target_index].next_index;
    route->path.node[new_index].prev_index = target_index;
    route->path.node[new_index].next_index = next_index;
    route->path.node[target_index].next_index = new_index;

    if (next_index != ROUTE_PATH_INDEX_NULL)
    {
        route->path.node[next_index].prev_index = new_index;
    }
    else
    {
        route->path.tail_index = new_index;
    }
    route->path.count++;

    EXIT_CRITICAL_SECTION();
    return true;
}

bool Route_Path_InsertBefore(Route_Node_t *route, Station_ID_t target_station_id,
                             Station_ID_t station_id)
{
    if (!route || !route->isValid || (target_station_id == STATION_ID_INVALID) ||
        (station_id == STATION_ID_INVALID))
    {
        return false;
    }

    ENTER_CRITICAL_SECTION();

    Route_Path_Index_t target_index;
    if (!path_find_index(&route->path, target_station_id, &target_index))
    {
        EXIT_CRITICAL_SECTION();
        return false;
    }

    Route_Path_Index_t new_index;
    if (!path_prepare_new_node(&route->path, station_id, &new_index))
    {
        EXIT_CRITICAL_SECTION();
        return false;
    }

    const Route_Path_Index_t prev_index = route->path.node[target_index].prev_index;
    route->path.node[new_index].prev_index = prev_index;
    route->path.node[new_index].next_index = target_index;
    route->path.node[target_index].prev_index = new_index;

    if (prev_index != ROUTE_PATH_INDEX_NULL)
    {
        route->path.node[prev_index].next_index = new_index;
    }
    else
    {
        route->path.head_index = new_index;
    }
    route->path.count++;

    EXIT_CRITICAL_SECTION();
    return true;
}

bool Route_Path_Remove(Route_Node_t *route, Station_ID_t station_id)
{
    if (!route || !route->isValid || (station_id == STATION_ID_INVALID))
    {
        return false;
    }

    ENTER_CRITICAL_SECTION();

    Route_Path_Index_t index;
    if (!path_find_index(&route->path, station_id, &index))
    {
        EXIT_CRITICAL_SECTION();
        return false;
    }

    const Route_Path_Index_t prev = route->path.node[index].prev_index;
    const Route_Path_Index_t next = route->path.node[index].next_index;

    if (prev != ROUTE_PATH_INDEX_NULL)
    {
        route->path.node[prev].next_index = next;
    }
    else
    {
        route->path.head_index = next;
    }

    if (next != ROUTE_PATH_INDEX_NULL)
    {
        route->path.node[next].prev_index = prev;
    }
    else
    {
        route->path.tail_index = prev;
    }

    route->path.node[index].isValid = false;
    route->path.node[index].station_id = STATION_ID_INVALID;
    route->path.node[index].prev_index = ROUTE_PATH_INDEX_NULL;
    route->path.node[index].next_index = ROUTE_PATH_INDEX_NULL;
    route->path.count--;

    EXIT_CRITICAL_SECTION();
    return true;
}

bool Route_Path_Contains(const Route_Node_t *route, Station_ID_t station_id)
{
    if (!route || !route->isValid)
    {
        return false;
    }
    return path_contains(&route->path, station_id);
}

bool Route_Path_GetNeighbor(const Route_Node_t *route,
                            Station_ID_t current_station_id,
                            Station_Direction_t direction,
                            Station_ID_t *neighbor_station_id)
{
    if (!route || !route->isValid || !neighbor_station_id)
    {
        return false;
    }
    *neighbor_station_id = STATION_ID_INVALID;

    Route_Path_Index_t current_index;
    if (!path_find_index(&route->path, current_station_id, &current_index))
    {
        return false;
    }

    const Route_Path_Index_t neighbor_index =
        (direction == STATION_DIR_REVERSE) ? route->path.node[current_index].prev_index
                                          : route->path.node[current_index].next_index;
    if ((neighbor_index == ROUTE_PATH_INDEX_NULL) ||
        (neighbor_index >= ROUTE_PATH_MAX_STATIONS) ||
        !route->path.node[neighbor_index].isValid)
    {
        return false;
    }

    *neighbor_station_id = route->path.node[neighbor_index].station_id;
    return true;
}

void Route_Path_ForEach(const Route_Node_t *route, void (*callback)(Station_ID_t station_id))
{
    if (!route || !route->isValid || !callback)
    {
        return;
    }
    Route_Path_Index_t cur = route->path.head_index;
    size_t steps = 0;
    while ((cur != ROUTE_PATH_INDEX_NULL) &&
           (cur < ROUTE_PATH_MAX_STATIONS) &&
           (steps < route->path.count))
    {
        if (!route->path.node[cur].isValid)
        {
            break;
        }
        callback(route->path.node[cur].station_id);
        cur = route->path.node[cur].next_index;
        steps++;
    }
}

void Route_Path_ForEachReverse(const Route_Node_t *route, void (*callback)(Station_ID_t station_id))
{
    if (!route || !route->isValid || !callback)
    {
        return;
    }
    Route_Path_Index_t cur = route->path.tail_index;
    size_t steps = 0;
    while ((cur != ROUTE_PATH_INDEX_NULL) &&
           (cur < ROUTE_PATH_MAX_STATIONS) &&
           (steps < route->path.count))
    {
        if (!route->path.node[cur].isValid)
        {
            break;
        }
        callback(route->path.node[cur].station_id);
        cur = route->path.node[cur].prev_index;
        steps++;
    }
}
