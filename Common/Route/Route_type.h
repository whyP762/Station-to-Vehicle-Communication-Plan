#ifndef __ROUTE_TYPE_H__
#define __ROUTE_TYPE_H__

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include "Station_type.h"
#include "Route_define.h"

typedef uint16_t Route_ID_t;
typedef uint8_t Route_Path_Index_t;

/* 路线路径节点：只保存站点ID，站点详细信息由全局Station_List提供 */
typedef struct Route_Path_Node
{
    Station_ID_t station_id;
    Route_Path_Index_t prev_index;
    Route_Path_Index_t next_index;
    bool isValid;
} Route_Path_Node_t;

typedef struct Route_Path
{
    Route_Path_Node_t node[ROUTE_PATH_MAX_STATIONS];
    Route_Path_Index_t head_index;
    Route_Path_Index_t tail_index;
    size_t count;
} Route_Path_t;

typedef struct Route_Node
{
    Route_ID_t id;
    bool isValid;
    char name[ROUTE_NAME_MAX_LEN];
    Route_Path_t path;
    uint8_t prev_index;
    uint8_t next_index;
} Route_Node_t;

typedef struct Route_List
{
    Route_Node_t node[ROUTE_LIST_MAX_COUNT];
    bool isInited;
    size_t count;
    uint8_t head_index;
    uint8_t tail_index;
} Route_List_t;

/* 路线列表管理 */
bool Route_List_Init(Route_List_t *list);
bool Route_List_Add(Route_List_t *list, Route_Node_t route);
bool Route_List_Remove(Route_List_t *list, Route_ID_t id);
size_t Route_List_GetCount(const Route_List_t *list);
Route_Node_t *Route_List_Find(Route_List_t *list, Route_ID_t id);
const Route_Node_t *Route_List_FindConst(const Route_List_t *list, Route_ID_t id);
bool Route_List_ContainsStation(const Route_List_t *list,
                                Route_ID_t route_id,
                                Station_ID_t station_id);
void Route_List_ForEach(const Route_List_t *list, void (*callback)(const Route_Node_t *route));
void Route_List_ForEachReverse(const Route_List_t *list, void (*callback)(const Route_Node_t *route));

/* 路线路径管理 */
size_t Route_Path_GetCount(const Route_Node_t *route);
bool Route_Path_Append(Route_Node_t *route, Station_ID_t station_id);
bool Route_Path_InsertAfter(Route_Node_t *route, Station_ID_t target_station_id, Station_ID_t station_id);
bool Route_Path_InsertBefore(Route_Node_t *route, Station_ID_t target_station_id, Station_ID_t station_id);
bool Route_Path_Remove(Route_Node_t *route, Station_ID_t station_id);
bool Route_Path_Contains(const Route_Node_t *route, Station_ID_t station_id);
bool Route_Path_GetNeighbor(const Route_Node_t *route,
                            Station_ID_t current_station_id,
                            Station_Direction_t direction,
                            Station_ID_t *neighbor_station_id);
void Route_Path_ForEach(const Route_Node_t *route, void (*callback)(Station_ID_t station_id));
void Route_Path_ForEachReverse(const Route_Node_t *route, void (*callback)(Station_ID_t station_id));

#endif // !__ROUTE_TYPE_H__
