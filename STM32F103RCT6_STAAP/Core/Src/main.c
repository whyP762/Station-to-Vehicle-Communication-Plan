/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "dma.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "app_config.h"
#include "app_log.h"
#include "app_protocol.h"
#include "Log.h"
#include "Station_type.h"
#include "Route_type.h"
#include <stdio.h>
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */
/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
Station_List_t station_list_test;
Station_Node_t station_node_test = {0};
#if APP_STATION_LIST_TEST_ENABLE
void print_station_node(const Station_Node_t node)
{
    LOG_DEBUG("Station ID: %u, Name: %s, AP Name: %s, AP Password: %s, IP Address: %s",
              node.id, node.name, node.AP_name, node.AP_password, node.IP_address);
}

static void station_test_make_node(Station_Node_t *node, Station_ID_t id)
{
    memset(node, 0, sizeof(*node));
    node->id = id;
    snprintf(node->name, sizeof(node->name), "Station_%u", (unsigned)id);
    snprintf(node->AP_name, sizeof(node->AP_name), "AP_%u", (unsigned)id);
    snprintf(node->AP_password, sizeof(node->AP_password), "Password_%u", (unsigned)id);
    snprintf(node->IP_address, sizeof(node->IP_address), "192.168.0.%u", (unsigned)id);
}
#endif

#if APP_ROUTE_LIST_TEST_ENABLE
Route_List_t route_list_test;

static void route_test_make_route(Route_Node_t *route, Route_ID_t id, const char *name)
{
    memset(route, 0, sizeof(*route));
    route->id = id;
    snprintf(route->name, sizeof(route->name), "%s", name);
}

static void print_route_station(Station_ID_t station_id)
{
    LOG_DEBUG("Route station ID: %u", (unsigned)station_id);
}

static void print_route_node(const Route_Node_t *route)
{
    LOG_DEBUG("Route ID: %u, Name: %s, Path count: %zu",
              (unsigned)route->id, route->name, route->path.count);
}
#endif
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  AppLog_Init();
  LOG_INFO("STM32 init start");

  if (!AppProtocol_Init())
  {
    LOG_FATAL("AppProtocol_Init failed");
    Error_Handler();
  }

  LOG_INFO("STM32 init done, protocol on USART2, log on USART1");
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  uint32_t last_blink_tick = HAL_GetTick();
#if APP_STATION_LIST_TEST_ENABLE
  Station_List_Init(&station_list_test);

  /* 1. 填满 32 个节点，第 33 个应失败 */
  for (size_t i = 0; i < STATION_NODE_MAX_COUNT + 1; i++)
  {
    station_test_make_node(&station_node_test, (Station_ID_t)(i + 1));
    bool ret = Station_List_Add(&station_list_test, station_node_test);
    LOG_DEBUG("Add station %zu: %s", i + 1, (ret) ? "Success" : "Failed");
  }
  LOG_DEBUG("Full count=%zu expect=32", Station_List_GetCount(&station_list_test));

  /* 2. 重复 ID 应失败 */
  station_test_make_node(&station_node_test, 10);
  LOG_DEBUG("Duplicate ID 10: %s expect=Failed",
            (Station_List_Add(&station_list_test, station_node_test)) ? "Success" : "Failed");

  /* 3. 删除头/尾/中间/不存在的节点 */
  LOG_DEBUG("Remove head ID 1: %s expect=Success",
            (Station_List_Remove(&station_list_test, 1)) ? "Success" : "Failed");
  LOG_DEBUG("Remove tail ID 32: %s expect=Success",
            (Station_List_Remove(&station_list_test, 32)) ? "Success" : "Failed");
  LOG_DEBUG("Remove mid ID 5: %s expect=Success",
            (Station_List_Remove(&station_list_test, 5)) ? "Success" : "Failed");
  LOG_DEBUG("Remove missing ID 999: %s expect=Failed",
            (Station_List_Remove(&station_list_test, 999)) ? "Success" : "Failed");
  LOG_DEBUG("After remove count=%zu expect=29", Station_List_GetCount(&station_list_test));
  Station_List_ForEach(&station_list_test, print_station_node);

  /* 4. 删除后重新添加，验证空闲槽位复用 */
  station_test_make_node(&station_node_test, 100);
  LOG_DEBUG("Re-add ID 100: %s expect=Success",
            (Station_List_Add(&station_list_test, station_node_test)) ? "Success" : "Failed");
  LOG_DEBUG("Reuse count=%zu expect=30", Station_List_GetCount(&station_list_test));

  /* 5. 删除到空表 */
  bool remove_all_ok = true;
  for (Station_ID_t id = 2; id <= 31; id++)
  {
    if (id == 5)
    {
      continue;
    }
    if (!Station_List_Remove(&station_list_test, id))
    {
      remove_all_ok = false;
    }
  }
  if (!Station_List_Remove(&station_list_test, 100))
  {
    remove_all_ok = false;
  }
  LOG_DEBUG("Remove all: %s count=%zu expect=0",
            remove_all_ok ? "Success" : "Failed",
            Station_List_GetCount(&station_list_test));

  /* 6. 空表再加再删 */
  station_test_make_node(&station_node_test, 200);
  LOG_DEBUG("Add to empty ID 200: %s expect=Success",
            (Station_List_Add(&station_list_test, station_node_test)) ? "Success" : "Failed");
  LOG_DEBUG("Empty-add count=%zu expect=1", Station_List_GetCount(&station_list_test));
  LOG_DEBUG("Remove ID 200: %s expect=Success",
            (Station_List_Remove(&station_list_test, 200)) ? "Success" : "Failed");
  LOG_DEBUG("Remove ID 200 again: %s expect=Failed",
            (Station_List_Remove(&station_list_test, 200)) ? "Success" : "Failed");
  LOG_DEBUG("Final count=%zu expect=0", Station_List_GetCount(&station_list_test));

  /* 7. 指定节点插入 + 正反向遍历 + 方向邻居 */
  Station_List_Init(&station_list_test);
  station_test_make_node(&station_node_test, 10);
  (void)Station_List_Add(&station_list_test, station_node_test);
  station_test_make_node(&station_node_test, 20);
  (void)Station_List_Add(&station_list_test, station_node_test);
  station_test_make_node(&station_node_test, 30);
  (void)Station_List_Add(&station_list_test, station_node_test);

  station_test_make_node(&station_node_test, 15);
  LOG_DEBUG("InsertAfter 10->15: %s expect=Success",
            (Station_List_InsertAfter(&station_list_test, 10, station_node_test)) ? "Success" : "Failed");
  station_test_make_node(&station_node_test, 5);
  LOG_DEBUG("InsertBefore 10->5: %s expect=Success",
            (Station_List_InsertBefore(&station_list_test, 10, station_node_test)) ? "Success" : "Failed");
  station_test_make_node(&station_node_test, 1);
  LOG_DEBUG("InsertBefore 5->1: %s expect=Success",
            (Station_List_InsertBefore(&station_list_test, 5, station_node_test)) ? "Success" : "Failed");
  station_test_make_node(&station_node_test, 40);
  LOG_DEBUG("InsertAfter 30->40: %s expect=Success",
            (Station_List_InsertAfter(&station_list_test, 30, station_node_test)) ? "Success" : "Failed");

  station_test_make_node(&station_node_test, 50);
  LOG_DEBUG("InsertAfter missing 999: %s expect=Failed",
            (Station_List_InsertAfter(&station_list_test, 999, station_node_test)) ? "Success" : "Failed");
  station_test_make_node(&station_node_test, 15);
  LOG_DEBUG("Insert duplicate 15: %s expect=Failed",
            (Station_List_InsertBefore(&station_list_test, 10, station_node_test)) ? "Success" : "Failed");
  LOG_DEBUG("Insert result count=%zu expect=7", Station_List_GetCount(&station_list_test));

  LOG_DEBUG("Forward order expect 1,5,10,15,20,30,40");
  Station_List_ForEach(&station_list_test, print_station_node);
  LOG_DEBUG("Reverse order expect 40,30,20,15,10,5,1");
  Station_List_ForEachReverse(&station_list_test, print_station_node);

  Station_ID_t neighbor = STATION_ID_INVALID;
  bool has_neighbor = Station_List_GetNeighbor(&station_list_test, 10, STATION_DIR_FORWARD, &neighbor);
  LOG_DEBUG("Neighbor 10 forward: %s id=%u expect 15",
            has_neighbor ? "Success" : "Failed", neighbor);
  has_neighbor = Station_List_GetNeighbor(&station_list_test, 10, STATION_DIR_REVERSE, &neighbor);
  LOG_DEBUG("Neighbor 10 reverse: %s id=%u expect 5",
            has_neighbor ? "Success" : "Failed", neighbor);
  has_neighbor = Station_List_GetNeighbor(&station_list_test, 1, STATION_DIR_REVERSE, &neighbor);
  LOG_DEBUG("Neighbor head reverse: %s expect=Failed", has_neighbor ? "Success" : "Failed");
  has_neighbor = Station_List_GetNeighbor(&station_list_test, 40, STATION_DIR_FORWARD, &neighbor);
  LOG_DEBUG("Neighbor tail forward: %s expect=Failed", has_neighbor ? "Success" : "Failed");
#endif

#if APP_ROUTE_LIST_TEST_ENABLE
  Route_List_Init(&route_list_test);
  Route_Node_t route_tmp;

  route_test_make_route(&route_tmp, 101, "Route_A");
  LOG_DEBUG("Add route 101: %s expect=Success",
            (Route_List_Add(&route_list_test, route_tmp)) ? "Success" : "Failed");
  route_test_make_route(&route_tmp, 102, "Route_B");
  LOG_DEBUG("Add route 102: %s expect=Success",
            (Route_List_Add(&route_list_test, route_tmp)) ? "Success" : "Failed");
  route_test_make_route(&route_tmp, 103, "Route_C");
  LOG_DEBUG("Add route 103: %s expect=Success",
            (Route_List_Add(&route_list_test, route_tmp)) ? "Success" : "Failed");
  route_test_make_route(&route_tmp, 101, "Route_Dup");
  LOG_DEBUG("Duplicate route 101: %s expect=Failed",
            (Route_List_Add(&route_list_test, route_tmp)) ? "Success" : "Failed");
  LOG_DEBUG("Route count=%zu expect=3", Route_List_GetCount(&route_list_test));

  Route_Node_t *route101 = Route_List_Find(&route_list_test, 101);
  LOG_DEBUG("Find route 101: %s expect=Success", route101 ? "Success" : "Failed");
  if (route101)
  {
    LOG_DEBUG("Append station 1: %s", Route_Path_Append(route101, 1) ? "Success" : "Failed");
    LOG_DEBUG("Append station 2: %s", Route_Path_Append(route101, 2) ? "Success" : "Failed");
    LOG_DEBUG("Append station 3: %s", Route_Path_Append(route101, 3) ? "Success" : "Failed");
    LOG_DEBUG("InsertAfter 1->10: %s expect=Success",
              Route_Path_InsertAfter(route101, 1, 10) ? "Success" : "Failed");
    LOG_DEBUG("InsertBefore 1->20: %s expect=Success",
              Route_Path_InsertBefore(route101, 1, 20) ? "Success" : "Failed");
    LOG_DEBUG("Remove station 10: %s expect=Success",
              Route_Path_Remove(route101, 10) ? "Success" : "Failed");
    LOG_DEBUG("Append duplicate 2: %s expect=Failed",
              Route_Path_Append(route101, 2) ? "Success" : "Failed");
    LOG_DEBUG("Append invalid ID: %s expect=Failed",
              Route_Path_Append(route101, STATION_ID_INVALID) ? "Success" : "Failed");
    LOG_DEBUG("InsertAfter missing 999: %s expect=Failed",
              Route_Path_InsertAfter(route101, 999, 77) ? "Success" : "Failed");
    LOG_DEBUG("Path count=%zu expect=4", Route_Path_GetCount(route101));

    LOG_DEBUG("Route path forward expect 20,1,2,3");
    Route_Path_ForEach(route101, print_route_station);
    LOG_DEBUG("Route path reverse expect 3,2,1,20");
    Route_Path_ForEachReverse(route101, print_route_station);

    Station_ID_t next_station = STATION_ID_INVALID;
    bool ok = Route_Path_GetNeighbor(route101, 1, STATION_DIR_FORWARD, &next_station);
    LOG_DEBUG("Path neighbor 1 forward: %s id=%u expect 2",
              ok ? "Success" : "Failed", (unsigned)next_station);
    ok = Route_Path_GetNeighbor(route101, 1, STATION_DIR_REVERSE, &next_station);
    LOG_DEBUG("Path neighbor 1 reverse: %s id=%u expect 20",
              ok ? "Success" : "Failed", (unsigned)next_station);
    ok = Route_Path_GetNeighbor(route101, 20, STATION_DIR_REVERSE, &next_station);
    LOG_DEBUG("Path neighbor head reverse: %s expect=Failed", ok ? "Success" : "Failed");
    ok = Route_Path_GetNeighbor(route101, 3, STATION_DIR_FORWARD, &next_station);
    LOG_DEBUG("Path neighbor tail forward: %s expect=Failed", ok ? "Success" : "Failed");

    LOG_DEBUG("Contains 101/2: %s expect=Success",
              Route_List_ContainsStation(&route_list_test, 101, 2) ? "Success" : "Failed");
    LOG_DEBUG("Contains 101/99: %s expect=Failed",
              Route_List_ContainsStation(&route_list_test, 101, 99) ? "Success" : "Failed");
    LOG_DEBUG("Contains missing route: %s expect=Failed",
              Route_List_ContainsStation(&route_list_test, 999, 2) ? "Success" : "Failed");
  }

  LOG_DEBUG("Remove route 102: %s expect=Success",
            Route_List_Remove(&route_list_test, 102) ? "Success" : "Failed");
  LOG_DEBUG("Find removed 102: %s expect=Failed",
            Route_List_Find(&route_list_test, 102) ? "Success" : "Failed");
  route_test_make_route(&route_tmp, 104, "Route_D");
  LOG_DEBUG("Re-add route 104: %s expect=Success",
            Route_List_Add(&route_list_test, route_tmp) ? "Success" : "Failed");
  LOG_DEBUG("Route count=%zu expect=3", Route_List_GetCount(&route_list_test));

  LOG_DEBUG("Route list forward expect 101,103,104");
  Route_List_ForEach(&route_list_test, print_route_node);
  LOG_DEBUG("Route list reverse expect 104,103,101");
  Route_List_ForEachReverse(&route_list_test, print_route_node);
#endif

#if APP_PROTOCOL_DEMO_TX_ENABLE
  uint32_t last_send_tick = HAL_GetTick();
  uint8_t demo_payload = 23;
#endif
  while (1)
  {
    AppProtocol_Poll();

    const uint32_t now = HAL_GetTick();
    if ((now - last_blink_tick) >= APP_LED_INTERVAL_MS)
    {
      last_blink_tick = now;
      HAL_GPIO_TogglePin(APP_LED_GPIO_PORT, APP_LED_PIN);
    }

#if APP_PROTOCOL_DEMO_TX_ENABLE
    if ((now - last_send_tick) >= APP_PROTOCOL_DEMO_TX_INTERVAL_MS)
    {
      last_send_tick = now;
      bool ret = AppProtocol_Send(APP_PROTOCOL_DEMO_FRAME_TYPE, &demo_payload, 1);
      LOG_DEBUG("send?:%s", (ret) ? "Y" : "N");
    }
#endif
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
  AppProtocol_OnRxEvent(huart, Size);
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  AppProtocol_OnError(huart);
}
/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add here his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
