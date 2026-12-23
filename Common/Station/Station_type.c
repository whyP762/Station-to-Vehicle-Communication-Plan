#include "Station_type.h"

static bool station_find_index(const Station_List_t *list,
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

static bool station_prepare_new_node(Station_List_t *list,
                                     const Station_Node_t *node,
                                     Station_Index_t *out_slot)
{
    if (!list || !node || !out_slot || (node->id == STATION_ID_INVALID))
    {
        return false;
    }
    if (list->count >= STATION_NODE_MAX_COUNT)
    {
        return false;
    }

    // 检查ID是否重复
    for (size_t i = 0; i < STATION_NODE_MAX_COUNT; i++)
    {
        if (list->node[i].isValid && list->node[i].id == node->id)
        {
            return false;
        }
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
 * @attention  确保list生命周期长于Station_List_t结构体
 */
bool Station_List_Init(Station_List_t *list)
{
    if (!list)
    {
        return false;           // 空指针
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
 * @param    node      待添加节点（按值传入，内部会拷贝并清理索引字段）
 * @return   true      添加成功
 * @return   false     参数错误、ID无效/重复或列表已满
 */
bool Station_List_Add(Station_List_t *list, Station_Node_t node)
{
    if (!list || !list->isInited || (node.id == STATION_ID_INVALID))
    {
        return false;
    }

    ENTER_CRITICAL_SECTION();

    Station_Index_t new_index;
    if (!station_prepare_new_node(list, &node, &new_index))
    {
        EXIT_CRITICAL_SECTION();
        return false;
    }

    if (list->tail_index == STATION_NEXT_INDEX_NULL)
    {
        // 列表为空，添加第一个节点
        list->head_index = new_index;
        list->tail_index = new_index;
    }
    else
    {
        // 列表不为空，挂到尾部
        list->node[new_index].prev_index = list->tail_index;
        list->node[list->tail_index].next_index = new_index;
        list->tail_index = new_index;
    }
    list->count++;

    EXIT_CRITICAL_SECTION();
    return true;
}

/**
 * @brief    在指定ID节点的后继插入新节点
 *
 * @param    list       站点列表
 * @param    target_id  目标节点ID
 * @param    node       新节点
 * @return   true       插入成功
 * @return   false      参数错误、目标不存在、ID无效/重复或列表已满
 */
bool Station_List_InsertAfter(Station_List_t *list, Station_ID_t target_id, Station_Node_t node)
{
    if (!list || !list->isInited ||
        (target_id == STATION_ID_INVALID) || (node.id == STATION_ID_INVALID))
    {
        return false;
    }

    ENTER_CRITICAL_SECTION();

    Station_Index_t target_index;
    if (!station_find_index(list, target_id, &target_index))
    {
        EXIT_CRITICAL_SECTION();
        return false;
    }

    Station_Index_t new_index;
    if (!station_prepare_new_node(list, &node, &new_index))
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
 * @brief    在指定ID节点的前驱插入新节点
 *
 * @param    list       站点列表
 * @param    target_id  目标节点ID
 * @param    node       新节点
 * @return   true       插入成功
 * @return   false      参数错误、目标不存在、ID无效/重复或列表已满
 */
bool Station_List_InsertBefore(Station_List_t *list, Station_ID_t target_id, Station_Node_t node)
{
    if (!list || !list->isInited ||
        (target_id == STATION_ID_INVALID) || (node.id == STATION_ID_INVALID))
    {
        return false;
    }

    ENTER_CRITICAL_SECTION();

    Station_Index_t target_index;
    if (!station_find_index(list, target_id, &target_index))
    {
        EXIT_CRITICAL_SECTION();
        return false;
    }

    Station_Index_t new_index;
    if (!station_prepare_new_node(list, &node, &new_index))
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
 * @brief    按ID删除节点
 *
 * @param    list      站点列表
 * @param    id        站点ID
 * @return   true      删除成功
 * @return   false     参数错误或未找到
 */
bool Station_List_Remove(Station_List_t *list, Station_ID_t id)
{
    if (!list || !list->isInited || id == STATION_ID_INVALID)
    {
        return false;           // 空指针、未初始化或无效ID
    }

    ENTER_CRITICAL_SECTION();

    for (size_t i = 0; i < STATION_NODE_MAX_COUNT; i++)
    {
        if (list->node[i].isValid && list->node[i].id == id)
        {
            const Station_Index_t prev = list->node[i].prev_index;
            const Station_Index_t next = list->node[i].next_index;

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

            list->node[i].isValid = false;
            list->node[i].id = STATION_ID_INVALID;
            list->node[i].prev_index = STATION_NEXT_INDEX_NULL;
            list->node[i].next_index = STATION_NEXT_INDEX_NULL;
            list->count--;

            EXIT_CRITICAL_SECTION();
            return true;
        }
    }

    EXIT_CRITICAL_SECTION();
    return false;       // 没找到或者节点无效
}

size_t Station_List_GetCount(const Station_List_t *list)
{
    if (!list || !list->isInited)
    {
        return 0;           // 空指针或未初始化
    }
    return list->count;
}

/**
 * @brief    获取当前节点按方向相邻的站点ID
 *
 * @param    list         站点列表
 * @param    current_id   当前站点ID
 * @param    direction    正向取 next，反向取 prev
 * @param    neighbor_id  输出相邻站点ID
 * @return   true         找到相邻节点
 * @return   false        参数错误或没有相邻节点
 */
bool Station_List_GetNeighbor(const Station_List_t *list,
                              Station_ID_t current_id,
                              Station_Direction_t direction,
                              Station_ID_t *neighbor_id)
{
    if (!list || !list->isInited || !neighbor_id)
    {
        return false;
    }
    *neighbor_id = STATION_ID_INVALID;

    Station_Index_t current_index;
    if (!station_find_index(list, current_id, &current_index))
    {
        return false;
    }

    const Station_Index_t neighbor_index =
        (direction == STATION_DIR_REVERSE) ? list->node[current_index].prev_index
                                          : list->node[current_index].next_index;
    if ((neighbor_index == STATION_NEXT_INDEX_NULL) ||
        (neighbor_index >= STATION_NODE_MAX_COUNT) ||
        !list->node[neighbor_index].isValid)
    {
        return false;
    }

    *neighbor_id = list->node[neighbor_index].id;
    return true;
}

void Station_List_ForEach(const Station_List_t *list, void (*callback)(const Station_Node_t node))
{
    if (!list || !list->isInited || !callback)
    {
        return;           // 空指针或未初始化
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
        callback(list->node[cur]);
        cur = list->node[cur].next_index;
        steps++;
    }
}

void Station_List_ForEachReverse(const Station_List_t *list, void (*callback)(const Station_Node_t node))
{
    if (!list || !list->isInited || !callback)
    {
        return;           // 空指针或未初始化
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
        callback(list->node[cur]);
        cur = list->node[cur].prev_index;
        steps++;
    }
}
