# 公交站-车辆通信系统开发计划

> 更新日期：2026-12-26  
> 目标：先把“方向”定下来，再按里程碑推进，避免功能继续堆叠导致主次不清。

---

## 1. 先定方向（项目边界与职责）

### 1.1 总的职责划分

| 模块 | 负责端 | 说明 |
|---|---|---|
| WiFi AP / STA / APSTA | ESP32 | 站点开 AP，车辆开 APSTA；车辆 STA 连路线上的站点 AP |
| WiFi 扫描与 AP 选择 | ESP32 | 只连接本车路线表里的站点 AP，不连路线外的 AP |
| UDP 网络通信 | ESP32 | 站点广播人数，车辆接收；CLEAR 请求/确认 |
| Web / HTTP / 调试页面 | ESP32 | 用户状态页 + `/debug` 图形化配置 |
| NVS 配置持久化 | ESP32 | 配置的唯一权威源；STM32 只保存 RAM 副本 |
| mDNS | ESP32 | `station.local` / `vehicle.local`（仅 AP 接口） |
| 本地按键 / K2 输入 | STM32 | 本地方向、人数等实时输入 |
| 运行态人数 / 方向 | STM32 | 站点负责采集人数和当前方向；车辆负责显示 |
| DS1302 / RTC | STM32 | 时间由 ESP32 通过 `TIME_SET` 下发 |
| TFT / LVGL / 辅助显示 | STM32 | 渲染只在 STM32 本地完成 |
| UART 协议 v2 | 两端 | 帧格式、SEQ、CRC32、ACK、重传、心跳 |
| 结构化命令 | 两端 | 统一 `CommandParam_t` + 编解码函数表 |

### 1.2 关键决策（不再摇摆）

1. **ESP32 不下发显示字符串/像素**，只下发结构化命令。
2. **完整路线表只在车辆 ESP32 上**；站点 ESP32 只保存最多 8 条路线摘要。
3. **STM32 不放完整路线表、不直接管 NVS**；上电后通过 `CFG_DATA` 获取配置，靠 `config_version` 校验。
4. **配置版本 `config_version` 与网络协议版本 `proto_ver` 分开**：
   - `config_version`：配置修改后递增，NVS/CFG_DATA/人数包使用；
   - `proto_ver`：UDP 包格式版本，当前为 1。
5. **方向的权威源**：
   - 路线配置里的正/反向两张站点表：属于 ESP32 配置；
   - 运行时“当前方向”：属于 STM32 本地输入/运行态；
   - 站点 STM32 通过 `COUNTS_REPORT.dir` 上报当前方向，站点 ESP32 缓存并 UDP 广播，车辆 ESP32 转发给车辆 STM32。
   - ESP32 不主动猜方向，也不抢本地按键的权威。
6. **网络拓扑**：
   - 站点 SoftAP：`192.168.4.1/24`，mDNS `station.local`；
   - 车辆自己的 SoftAP（APSTA）：`192.168.5.1/24`，mDNS `vehicle.local`；
   - 车辆 STA 连站点 AP 时使用静态 IP `192.168.4.200+`（具体映射后续定）；
   - 站点 UDP 广播地址 `192.168.4.255:8888`。
7. **可靠性策略**：
   - 人数广播：周期 1s + 变化立即发送，无 ACK，允许丢包，接收方按 `route_id` 过滤、按 `seq` 去重；
   - CLEAR：请求/确认 + 超时重试 + 按 `seq` 匹配；
   - UART 链路：继续使用现有停等 ACK 和心跳；
   - 不以 JSON 做 UDP 数据，不把 UART protocol v2 整套状态机搬到 UDP。
8. **暂缓/不做**：
   - 不做车牌 / 路线 `plate` 字段；
   - 暂不做 OTA、云服务器、ESP-NOW 改造；
   - 不做复杂大状态机，优先纯函数策略 + 小状态机；
   - 暂不做 Android 浏览器 `.local` 兼容兜底（保留 IP 访问）。

---

## 2. 当前进度总览

| 模块 | 状态 | 说明 |
|---|---|---|
| UART protocol v2 | ✅ 完成 | 帧头/帧尾、CRC32、SEQ、ACK、重传、心跳、TX 队列、三次握手 |
| 统一命令接口 | ✅ 完成 | `CommandParam_t` 联合体 + codec 表 + 两端 handler 表 |
| Route 双方向模型 | ✅ 完成 | `Route_Node_t.stations[2]`，站点摘要 / 车辆完整路线 |
| NVS 配置校验与更新 | ✅ 完成 | 站点/车辆配置读写，`config_version` 自动递增，互斥锁 |
| ESP32 Web 服务器 | ✅ 完成 | `/`、`/status`、`/debug`、`/debug/info`、`/debug/config` |
| 图形化调试页面 | ✅ 完成 | 站点/车辆配置增删改，浅色主题，保存后 3 秒倒计时自动重启 |
| 站点 AP 配置持久化 | ✅ 完成 | NVS 保存 SSID/密码/信道，启动读取，调试页可编辑 |
| 车辆本地 AP 配置持久化 | ✅ 完成 | NVS `vehicle_ap`，APSTA 独立网段 `192.168.5.1/24` |
| mDNS | ✅ 完成 | 固定 `station.local` / `vehicle.local`，只在 AP 接口应答 |
| UDP 包编解码 + socket 层 | ✅ 完成 | 原生 BSD socket，绑定 8888，非阻塞；站点周期/变化广播已接入桥接层 |
| `app_udp` 队列解耦 | ✅ 完成 | `app_udp_post_tx()` / `app_udp_take_rx()` 通过 tx/rx `xQueue` 与 `app_bridge` 交互；`app_udp` 不再 include `app_commands` |
| `app_bridge` 桥接层 | ✅ 完成 | 站点 `COUNTS_REPORT → UDP`、车辆 `UDP → COUNTS_UPDATE` 转换都在这里 |
| `app_wifi` 事件队列 | ✅ 完成 | `esp_event` 回调只入队；`app_wifi_poll()` 主循环处理 WiFi/IP 事件 |
| 车辆 STA 异步扫描 | ✅ 部分完成 | 能扫描并获取 AP 列表，`SCAN_DONE` 已通过事件队列处理；目前仍带测试打印和连续扫描节奏 |
| 路线内 AP 选择策略 | ❌ 未做 | 按车辆路线表 `AP_name` + RSSI 选择 |
| 车辆 STA 配置/连接/静态 IP | ❌ 未做 | 下一步主要任务 |
| 连接/断开/重连状态机 | ❌ 未做 | 事件已入队，但还没有连接状态机 |
| `NET_STATUS` 上报 STM32 | ❌ 未做 | 已有命令定义和 STM32 处理函数；需经桥接层/主循环 |
| 双板人数 UDP 闭环 | ❌ 未做 | 需等车辆 STA 连上站点 AP |
| CLEAR 跨站流程 | ❌ 未做 | 需要 UDP 请求/确认/重试，接入 `app_bridge` |
| STM32 按键/方向/显示/RTC | ❌ 未做 | 后续本地功能 |
| 当前改动提交/PR | 🟡 待处理 | UDP、`app_bridge`、AP 持久化、mDNS、WiFi 事件队列等尚未提交 |

---

## 3. 里程碑计划

### M1：连接层闭环（下一步重点）

目标：车辆 ESP32 能自动连上路线上的站点 AP，并收到站点人数广播转给 STM32。

当前基础：异步扫描和 `SCAN_DONE` 事件队列已完成，下面从 AP 选择开始。

| 序号 | 任务 | 端 | 验收标准 |
|---|---|---|---|
| M1-1 | 路线内 AP 选择策略 | ESP32 | 只选正/反向站点表中的 `AP_name`，按 RSSI 选最强，过滤过弱信号 |
| M1-2 | 车辆 STA 配置与连接 | ESP32 | 使用选中站点的 `AP_name/AP_password` 配置 `WIFI_IF_STA` 并 `esp_wifi_connect()` |
| M1-3 | 静态 IP 配置 | ESP32 | 连上站点 AP 后获得 `192.168.4.200+node_id` 静态 IP，能 ping 通 `192.168.4.1` |
| M1-4 | 重连/退避状态机 | ESP32 | 处理 `STA_CONNECTED`/`STA_DISCONNECTED`/`GOT_IP`，断线后重新扫描重连，移除测试打印和连续扫描 |
| M1-5 | `NET_STATUS` 上报 | ESP32→STM32 | 扫描/连接/断开状态变化时 STM32 能收到；通过 `app_bridge` 或 `main.c` 桥接，不让 `app_wifi` 直接依赖命令层 |
| M1-6 | 双板跑通人数广播 | 双端 | 站点 STM32 `COUNTS_REPORT` → 车辆 STM32 `COUNTS_UPDATE` 显示一致 |

注意：车辆 `Route_Node_t` 约 4KB，不能在主循环/`app_wifi` 函数栈上直接定义局部拷贝，要放静态缓冲或模块自有状态。

### M2：业务闭环（CLEAR / 时间）

| 序号 | 任务 | 端 | 验收标准 |
|---|---|---|---|
| M2-1 | 站点端人数真实来源 | STM32→ESP32 | 用本地输入生成 `COUNTS_REPORT`，方向随当前 `dir` |
| M2-2 | CLEAR_REQ 跨站转发 | 双端 | 车辆 STM32 发 `CLEAR_REQ` → 站点 STM32 清人数 → 回 `CLEAR_DONE`；跨层动作放 `app_bridge` |
| M2-3 | CLEAR 超时重试/去重 | ESP32 | 丢包时能重发，重复请求不会重复清零 |
| M2-4 | 时间同步 | ESP32→STM32 | Web/ESP32 下发 `TIME_SET`，STM32 能收到（DS1302 接入后写 RTC） |
| M2-5 | 掉线/恢复策略 | 双端 | 站点 AP 消失、UDP 超时后车辆能显示离线并自动重连 |

### M3：STM32 本地功能

| 序号 | 任务 | 端 | 验收标准 |
|---|---|---|---|
| M3-1 | 按键/K2 输入 | STM32 | 能修改本地等待人数和方向 |
| M3-2 | 方向状态变量 | STM32 | `AppRuntime_SetDirection/GetDirection`，上报自动带上 |
| M3-3 | 显示/LVGL 页面 | STM32 | 站点/车辆显示各自需要的路线、人数、方向、网络状态 |
| M3-4 | DS1302/RTC | STM32 | 上电读时间，`TIME_SET` 可校时 |
| M3-5 | 清理 STM32 冗余模块 | STM32 | 移除不用的 Route/Config 源，减小固件和心智负担 |

### M4：整理、测试、交付

| 序号 | 任务 | 验收标准 |
|---|---|---|
| M4-1 | 整理当前 ESP32 改动并提交 PR | 代码、依赖、分区、配置完整，可重新构建 |
| M4-2 | 编写联调测试步骤 | 站点/车辆/电脑 UDP/Web/mDNS 测试步骤可复现 |
| M4-3 | 更新架构文档和接口说明 | 与最终代码一致 |
| M4-4 | 硬件检查清单 | PA3 上拉、供电、AP 信道、天线/距离等 |

---

## 4. 下一轮只做这几件事（按顺序）

| 顺序 | 事项 | 产出 |
|---|---|---|
| 0 | 整理并提交当前 ESP32 基线改动（可选，确认后再做） | 干净的工作区 / PR |
| 1 | 路线 AP 选择纯函数 | 只选路线表内最强 AP |
| 2 | STA 配置 + 连接 + 静态 IP + 事件驱动重连 | 车辆能连站点 AP 并拿到 `192.168.4.x` |
| 3 | 通过 `app_bridge` / `main` 上报 `NET_STATUS` | STM32 能看到扫描/连接/断开状态 |
| 4 | 双板跑通人数 UDP 闭环 | 车辆 STM32 收到站点人数 |

暂时不要同时做：

- CLEAR 跨站；
- STM32 显示/按键大改；
- OTA/云服务器；
- 更多 Web 页面美化；
- 新配置字段。

---

## 5. 架构数据流速查

```text
配置流：
Web /debug --(HTTP JSON)--> ESP32 ConfigStore --(NVS)--> 重启生效
ESP32 ConfigStore --(CFG_DATA)--> STM32 AppRuntime（RAM 副本）

人数流（站点 -> 车辆）：
站点 STM32 --(COUNTS_REPORT)--> AppCommands --(缓存/变化标志)--> app_bridge
  --(app_udp_post_tx)--> app_udp txQueue --(UDP 广播)-->
车辆 app_udp rxQueue --(app_udp_take_rx)--> app_bridge
  --(COUNTS_UPDATE)--> AppCommands --(UART)--> 车辆 STM32

清零流（车辆 -> 站点，后续）：
车辆 STM32 --(CLEAR_REQ)--> AppCommands --(app_bridge)--> app_udp --(UDP CLEAR_REQ)-->
站点 app_udp --(app_bridge)--> AppCommands --(CLEAR_FORWARD)--> 站点 STM32
  --(CLEAR_DONE)--> AppCommands --(app_bridge)--> app_udp --(UDP CLEAR_DONE)-->
车辆 app_udp --(app_bridge)--> AppCommands --(CLEAR_DONE)--> 车辆 STM32
```

---

## 6. 当前线程/任务模型（ESP32）

主循环调用顺序：

```c
protocol_port_poll(PROTOCOL_POLL_INTERVAL_MS);
app_udp_poll();
app_bridge_poll();
app_http_poll();
app_wifi_poll();
app_wifi_scan_start();
// 心跳 / LED
```

| 执行上下文 | 负责内容 | 注意点 |
|---|---|---|
| `app_main` 主循环 | UART 协议轮询、UDP 队列收发、桥接、HTTP 延迟重启、WiFi 事件处理、扫描状态、心跳、LED | 业务状态主要在这里改 |
| `httpd` 任务 | HTTP 页面、JSON 解析、写入 ConfigStore | 通过互斥锁和 ConfigStore 交互；保存后设置延迟重启标志 |
| `esp_event` 任务 | WiFi/IP 事件 | 只做 `xQueueSend` 入队到 `app_wifi` 事件队列，业务处理回主循环 |
| mDNS / lwIP / WiFi 后台任务 | 网络协议栈 | 不需要业务代码关心 |

协议并发说明：

- `UART_protocol_t` 由 `app_main` 主循环单任务独占，RX 静态队列保持现状，不改成 FreeRTOS 字节队列；
- UART 发送通过 `protocol_port` 现有 TX 队列排队；
- 以后其他任务需要发命令时，通过命令队列交给主循环，或明确使用整对象锁。

---

## 7. 风险与提醒

- **ESP-IDF 复杂是正常的**：只掌握用到的 WiFi/事件/netif/socket/NVS/HTTP/mDNS 这几块即可。
- **一个状态只有一个权威源**：方向、人数、配置不要两端同时“猜”。
- **改动后必须编译验证**：ESP32 侧用 `idf.py build`，前端脚本用 `node --check`。
- **测试宏用完归零**：`APP_NVS_TEST_*`、`APP_CMD_TEST_*` 保持关闭。
- **NVS 格式版本**：修改站点/车辆 blob 布局时必须升 `CONFIG_NVS_FORMAT_VERSION`。
- **栈空间**：主任务栈约 3.5KB，`Route_Node_t` 约 4KB，不能作为局部变量直接放栈上。
- **配置字段联动**：新增配置字段通常要同时改 `config_store`、`app_http`、`app_html`、使用方模块和 NVS 版本，先列清单再动手。

---

## 8. 防耦合约定（当前执行版）

### 8.1 ConfigStore 保留为公共配置表

- 现有 API 暂不动，允许各模块读取配置；配置保存后统一 3 秒重启，重启时所有模块重新初始化。
- 不再为每个字段无限增加零散 getter；后续新增模块优先在初始化时取一次快照并自行保存。
- “配置变化保存后重启生效”是全局约定，运行中模块不做复杂热更新。

### 8.2 模块职责和明确通道

- **`app_wifi`**：只负责 WiFi 扫描、AP 选择、STA/AP 状态机；只依赖 ConfigStore；不直接 include `app_commands`/`app_udp`。`esp_event` 任务 → `xQueue` → `app_wifi_poll()` 主循环。
- **`app_udp`**：只负责 UDP 编解码、socket 收发和 tx/rx 队列；不 include `app_commands`，不包含业务过滤逻辑。
- **`app_bridge`**：UART 命令层和 UDP 网络层的唯一桥接点；站点人数上报、车辆人数过滤转发都在这里；后续 CLEAR 跨层流程也放这里。
- **`app_commands`**：负责 UART 命令分发、链路握手/心跳、人数缓存；禁止反向 include `app_udp`；`app_commands` 与 `protocol_port` 的现有双向调用先接受，后续需要换通信方式时通过回调注册调整。
- **`protocol_port`**：UART 底层 + protocol v2 帧收发；RX 静态队列不改 RTOS 队列，协议对象由主循环独占。
- **`app_http`**：配置编辑和页面展示入口；除 ConfigStore 外只读少量状态（`AppCommands_IsLinkReady()`、mDNS 地址）；配置保存后设置延迟重启标志。
- **`app_mdns`**：只依赖 ConfigStore 生成固定 mDNS 名称，只注册 AP 接口。
- **`main.c`**：只做初始化、主循环调度和少量跨模块桥接调用，不堆积业务规则。

### 8.3 当前耦合检查结论

| 关系 | 处理 |
|---|---|
| `app_udp -> app_commands` | 已拆开：改为 `app_udp` tx/rx 队列 + `app_bridge` |
| `app_wifi` 跨任务事件 | 已改为 WiFi 事件队列，回调只入队 |
| `app_http` 读 mdns / link_ready | 弱只读展示，可接受 |
| `ConfigStore` 公共 getter | 暂时接受，不再继续扩散 |
| `app_commands <-> protocol_port` | 已知双向依赖，先保留，后续按通信方式调整回调注册 |
| 后续 CLEAR / NET_STATUS | 统一经 `app_bridge` / `main.c` 桥接，禁止新增反向直接依赖 |
