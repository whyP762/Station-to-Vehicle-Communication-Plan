#include "Station_type.h"

static bool station_prepare_new_node(Station_List_t *list,
                                     const Station_Node_t *node,
                                     Station_Index_t *out_slot)
{
    if (!list || !list->isInited || !node || !out_slot ||
        (node->id == STATION_ID_INVALID))
    {
        return false;
    }
    if (list->count >= STATION_NODE_MAX_COUNT)
    {
        return false;
    }

    // 查找空闲节点槽位（链表顺序由 prev/next 维护，与槽位下标无关）
    size_t slot = 0;
    while (slot < STATION_NODE_MAX_COUNT && list->node[slot].isValid)
    {
        slot++;
    }
    if (slot >= STATION_NODE_MAX_COUNT)
    {
        return false;
    }

    Station_Index_t new_index = (Station_Index_t)slot;
    list->node[new_index] = *node;
    list->node[new_index].name[STATION_NAME_MAX_LEN - 1] = '\0';
    list->node[new_index].AP_name[STATION_AP_NAME_MAX_LEN - 1] = '\0';
    list->node[new_index].AP_password[STATION_AP_PASSWORD_MAX_LEN - 1] = '\0';
    list->node[new_index].IP_address[STATION_IP_ADDRESS_MAX_LEN - 1] = '\0';
    list->node[new_index].isValid = true;
    list->node[new_index].prev_index = STATION_NEXT_INDEX_NULL;
    list->node[new_index].next_index = STATION_NEXT_INDEX_NULL;

    *out_slot = new_index;
    return true;
}

/**
 * @brief    站点列表初始化
 *
 * @param    list      站点实例
 * @return   true      初始化成功
 * @return   false     初始化失败
 */
bool Station_List_Init(Station_List_t *list)
{
    if (!list)
    {
        return false;
    }
    memset(list, 0, sizeof(Station_List_t));
    list->head_index = STATION_NEXT_INDEX_NULL;
    list->tail_index = STATION_NEXT_INDEX_NULL;
    list->isInited = true;
    list->count = 0;
    return true;
}

/**
 * @brief    向站点列表尾部添加节点
 *
 * @param    list      站点列表
 * @param    node      待添加节点（按值拷贝并清理索引字段）
 * @return   true      添加成功
 * @return   false     参数错误、ID无效或列表已满
 * @note     station id 允许重复，重复站点是序列中的不同位置
 */
bool Station_List_Add(Station_List_t *list, const Station_Node_t *node)
{
    if (!list || !list->isInited || !node || (node->id == STATION_ID_INVALID))
    {
        return false;
    }

    ENTER_CRITICAL_SECTION();

    Station_Index_t new_index;
    if (!station_prepare_new_node(list, node, &new_index))
    {
        EXIT_CRITICAL_SECTION();
        return false;
    }

    if (list->tail_index == STATION_NEXT_INDEX_NULL)
    {
        list->head_index = new_index;
        list->tail_index = new_index;
    }
    else
    {
        list->node[new_index].prev_index = list->tail_index;
        list->node[list->tail_index].next_index = new_index;
        list->tail_index = new_index;
    }
    list->count++;

    EXIT_CRITICAL_SECTION();
    return true;
}

/**
 * @brief    在指定路径位置节点的后继插入新节点
 *
 * @param    list         站点列表
 * @param    target_index 目标节点在序列中的索引
 * @param    node         新节点
 * @return   true         插入成功
 * @return   false        参数错误、目标不存在或列表已满
 */
bool Station_List_InsertAfterIndex(Station_List_t *list,
                                   Station_Index_t target_index,
                                   const Station_Node_t *node)
{
    if (!list || !list->isInited || !node ||
        (target_index >= STATION_NODE_MAX_COUNT) ||
        !list->node[target_index].isValid ||
        (node->id == STATION_ID_INVALID))
    {
        return false;
    }

    ENTER_CRITICAL_SECTION();

    Station_Index_t new_index;
    if (!station_prepare_new_node(list, node, &new_index))
    {
        EXIT_CRITICAL_SECTION();
        return false;
    }

    const Station_Index_t next_index = list->node[target_index].next_index;

    list->node[new_index].prev_index = target_index;
    list->node[new_index].next_index = next_index;
    list->node[target_index].next_index = new_index;

    if (next_index != STATION_NEXT_INDEX_NULL)
    {
        list->node[next_index].prev_index = new_index;
    }
    else
    {
        list->tail_index = new_index;
    }
    list->count++;

    EXIT_CRITICAL_SECTION();
    return true;
}

/**
 * @brief    在指定路径位置节点的前驱插入新节点
 *
 * @param    list         站点列表
 * @param    target_index 目标节点在序列中的索引
 * @param    node         新节点
 * @return   true         插入成功
 * @return   false        参数错误、目标不存在或列表已满
 */
bool Station_List_InsertBeforeIndex(Station_List_t *list,
                                    Station_Index_t target_index,
                                    const Station_Node_t *node)
{
    if (!list || !list->isInited || !node ||
        (target_index >= STATION_NODE_MAX_COUNT) ||
        !list->node[target_index].isValid ||
        (node->id == STATION_ID_INVALID))
    {
        return false;
    }

    ENTER_CRITICAL_SECTION();

    Station_Index_t new_index;
    if (!station_prepare_new_node(list, node, &new_index))
    {
        EXIT_CRITICAL_SECTION();
        return false;
    }

    const Station_Index_t prev_index = list->node[target_index].prev_index;

    list->node[new_index].prev_index = prev_index;
    list->node[new_index].next_index = target_index;
    list->node[target_index].prev_index = new_index;

    if (prev_index != STATION_NEXT_INDEX_NULL)
    {
        list->node[prev_index].next_index = new_index;
    }
    else
    {
        list->head_index = new_index;
    }
    list->count++;

    EXIT_CRITICAL_SECTION();
    return true;
}

/**
 * @brief    按序列位置删除节点
 *
 * @param    list   站点列表
 * @param    index  要删除节点的索引
 * @return   true   删除成功
 * @return   false  参数错误或位置无效
 * @note     重复站点请按位置删除，避免 id 歧义
 */
bool Station_List_RemoveAt(Station_List_t *list, Station_Index_t index)
{
    if (!list || !list->isInited ||
        (index >= STATION_NODE_MAX_COUNT) ||
        !list->node[index].isValid)
    {
        return false;
    }

    ENTER_CRITICAL_SECTION();

    const Station_Index_t prev = list->node[index].prev_index;
    const Station_Index_t next = list->node[index].next_index;

    if (prev != STATION_NEXT_INDEX_NULL)
    {
        list->node[prev].next_index = next;
    }
    else
    {
        list->head_index = next;
    }

    if (next != STATION_NEXT_INDEX_NULL)
    {
        list->node[next].prev_index = prev;
    }
    else
    {
        list->tail_index = prev;
    }

    list->node[index].isValid = false;
    list->node[index].id = STATION_ID_INVALID;
    list->node[index].prev_index = STATION_NEXT_INDEX_NULL;
    list->node[index].next_index = STATION_NEXT_INDEX_NULL;
    list->count--;

    EXIT_CRITICAL_SECTION();
    return true;
}

/**
 * @brief    查找某个站点ID第一次出现的位置
 *
 * @param    list       站点列表
 * @param    id         站点逻辑ID
 * @param    out_index  输出节点索引
 * @return   true       找到
 * @return   false      未找到或参数错误
 */
bool Station_List_FindFirst(const Station_List_t *list,
                            Station_ID_t id,
                            Station_Index_t *out_index)
{
    if (!list || !list->isInited || (id == STATION_ID_INVALID) || !out_index)
    {
        return false;
    }

    for (size_t i = 0; i < STATION_NODE_MAX_COUNT; i++)
    {
        if (list->node[i].isValid && list->node[i].id == id)
        {
            *out_index = (Station_Index_t)i;
            return true;
        }
    }
    return false;
}

bool Station_List_Contains(const Station_List_t *list, Station_ID_t id)
{
    Station_Index_t index;
    return Station_List_FindFirst(list, id, &index);
}

const Station_Node_t *Station_List_GetNode(const Station_List_t *list,
                                           Station_Index_t index)
{
    if (!list || !list->isInited ||
        (index >= STATION_NODE_MAX_COUNT) ||
        !list->node[index].isValid)
    {
        return NULL;
    }
    return &list->node[index];
}

size_t Station_List_GetCount(const Station_List_t *list)
{
    if (!list || !list->isInited)
    {
        return 0;
    }
    return list->count;
}

/**
 * @brief    按路径位置获取相邻节点的索引
 *
 * @param    list           站点列表
 * @param    current_index  当前节点索引
 * @param    direction      正向取 next，反向取 prev
 * @param    neighbor_index 输出相邻节点索引
 * @return   true           找到相邻节点
 * @return   false          参数错误或没有相邻节点
 */
bool Station_List_GetNeighbor(const Station_List_t *list,
                              Station_Index_t current_index,
                              Station_Direction_t direction,
                              Station_Index_t *neighbor_index)
{
    if (!list || !list->isInited ||
        (current_index >= STATION_NODE_MAX_COUNT) ||
        !list->node[current_index].isValid ||
        !neighbor_index)
    {
        return false;
    }
    *neighbor_index = STATION_NEXT_INDEX_NULL;

    const Station_Index_t index =
        (direction == STATION_DIR_REVERSE) ? list->node[current_index].prev_index
                                           : list->node[current_index].next_index;
    if ((index == STATION_NEXT_INDEX_NULL) ||
        (index >= STATION_NODE_MAX_COUNT) ||
        !list->node[index].isValid)
    {
        return false;
    }

    *neighbor_index = index;
    return true;
}

void Station_List_ForEach(const Station_List_t *list,
                          void (*callback)(const Station_Node_t *node))
{
    if (!list || !list->isInited || !callback)
    {
        return;
    }
    Station_Index_t cur = list->head_index;
    size_t steps = 0;
    while ((cur != STATION_NEXT_INDEX_NULL) &&
           (cur < STATION_NODE_MAX_COUNT) &&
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

void Station_List_ForEachReverse(const Station_List_t *list,
                                 void (*callback)(const Station_Node_t *node))
{
    if (!list || !list->isInited || !callback)
    {
        return;
    }
    Station_Index_t cur = list->tail_index;
    size_t steps = 0;
    while ((cur != STATION_NEXT_INDEX_NULL) &&
           (cur < STATION_NODE_MAX_COUNT) &&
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
