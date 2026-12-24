#ifndef __ROUTE_TYPE_H__
#define __ROUTE_TYPE_H__

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include "Station_type.h"
#include "Route_define.h"

typedef uint16_t Route_ID_t;

/*
 * 路线节点直接拥有自己的站点序列：
 * Route -> Station_List_t -> Station_Node_t...
 * 站点的顺序由 Station_List_t 的双向索引链表维护，允许同一站点重复出现。
 */
typedef struct Route_Node
{
    Route_ID_t     id;
    bool           isValid;
    char           name[ROUTE_NAME_MAX_LEN];
    Station_List_t stations;
    uint8_t        prev_index;
    uint8_t        next_index;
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

/*
 * 创建一条空路线并挂到路线列表尾部。
 * 成功返回路线指针，失败返回 NULL；随后通过 Route_Station_* 添加站点。
 */
Route_Node_t *Route_List_Add(Route_List_t *list, Route_ID_t id, const char *name);
bool Route_List_Remove(Route_List_t *list, Route_ID_t id);
size_t Route_List_GetCount(const Route_List_t *list);
Route_Node_t *Route_List_Find(Route_List_t *list, Route_ID_t id);
const Route_Node_t *Route_List_FindConst(const Route_List_t *list, Route_ID_t id);
bool Route_List_ContainsStation(const Route_List_t *list,
                                Route_ID_t route_id,
                                Station_ID_t station_id);
void Route_List_ForEach(const Route_List_t *list, void (*callback)(const Route_Node_t *route));
void Route_List_ForEachReverse(const Route_List_t *list, void (*callback)(const Route_Node_t *route));

/* 路线内部站点序列管理 */
Station_List_t *Route_GetStations(Route_Node_t *route);
const Station_List_t *Route_GetStationsConst(const Route_Node_t *route);

bool Route_Station_Append(Route_Node_t *route, const Station_Node_t *station);
bool Route_Station_InsertAfterIndex(Route_Node_t *route,
                                    Station_Index_t target_index,
                                    const Station_Node_t *station);
bool Route_Station_InsertBeforeIndex(Route_Node_t *route,
                                     Station_Index_t target_index,
                                     const Station_Node_t *station);
bool Route_Station_RemoveAt(Route_Node_t *route, Station_Index_t index);
bool Route_FindStationFirst(const Route_Node_t *route,
                            Station_ID_t station_id,
                            Station_Index_t *out_index);
bool Route_HasStation(const Route_Node_t *route, Station_ID_t station_id);
size_t Route_GetStationCount(const Route_Node_t *route);
const Station_Node_t *Route_GetStation(const Route_Node_t *route,
                                       Station_Index_t index);
bool Route_GetNeighborByIndex(const Route_Node_t *route,
                              Station_Index_t current_index,
                              Station_Direction_t direction,
                              Station_Index_t *neighbor_index);

#endif // !__ROUTE_TYPE_H__
