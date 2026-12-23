#ifndef __STATION_TYPE_H__
#define __STATION_TYPE_H__

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include "Station_define.h"


typedef uint16_t Station_ID_t;
typedef uint8_t Station_Index_t;

typedef enum
{
    STATION_DIR_FORWARD = 0,     // 正向：head -> tail
    STATION_DIR_REVERSE = 1      // 反向：tail -> head
} Station_Direction_t;

typedef struct Station_Node
{
    Station_ID_t id;                // 唯一ID
    bool         isValid;            // 是否有效
    char         name[STATION_NAME_MAX_LEN];          // 名称
    char         AP_name[STATION_AP_NAME_MAX_LEN];       // AP名称
    char         AP_password[STATION_AP_PASSWORD_MAX_LEN];   // AP密码
    char         IP_address[STATION_IP_ADDRESS_MAX_LEN];    // IP地址
    Station_Index_t prev_index;      // 上一个节点索引
    Station_Index_t next_index;      // 下一个节点索引
}Station_Node_t;

typedef struct Station_List
{
    Station_Node_t node[STATION_NODE_MAX_COUNT];        // 节点列表
    bool          isInited;                             // 是否已初始化
    size_t        count;                                // 节点数量
    Station_Index_t head_index;                        // 头节点索引
    Station_Index_t tail_index;                        // 尾节点索引
}Station_List_t;

bool Station_List_Init(Station_List_t *list);
bool Station_List_Add(Station_List_t *list, Station_Node_t node);
bool Station_List_InsertAfter(Station_List_t *list, Station_ID_t target_id, Station_Node_t node);
bool Station_List_InsertBefore(Station_List_t *list, Station_ID_t target_id, Station_Node_t node);
bool Station_List_Remove(Station_List_t *list, Station_ID_t id);
size_t Station_List_GetCount(const Station_List_t *list);
bool Station_List_GetNeighbor(const Station_List_t *list,
                              Station_ID_t current_id,
                              Station_Direction_t direction,
                              Station_ID_t *neighbor_id);
void Station_List_ForEach(const Station_List_t *list, void (*callback)(const Station_Node_t node));
void Station_List_ForEachReverse(const Station_List_t *list, void (*callback)(const Station_Node_t node));

#endif // !__STATION_TYPE_H__
