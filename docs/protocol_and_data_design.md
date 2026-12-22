# 公交候车系统 —— 数据结构与通信协议设计

> 状态：草案 v0.1  
> 依据：`D:\公交站点系统功能构建.docx`、`D:\20261219*_WK` 现有实现说明  
> 适用工程：个人仓库 `Station-to-Vehicle-Communication-Plan`  
> 决策：校验统一使用 **CRC-32/ISO-HDLC**（32 位）；配置持久化放在 **ESP32-C3 的 NVS**；STM32 负责本地 UI、实时外设和渲染。

---

## 1. 系统角色与职责

| 角色 | 数量 | 硬件 | 主要职责 |
|---|---|---|---|
| 主机（站点） | 1 台 | STM32F103RCT6 + ESP32-C3 | 采集 9 路候车人数，对外广播；接收从机清零请求 |
| 从机（车辆） | 9 种线路，每种多台 | STM32F103RCT6 + ESP32-C3 | 接收广播，显示本线路人数；K1 请求清零 |

职责划分（避免“头重脚轻”和状态不一致）：

| 内容 | 归属 | 说明 |
|---|---|---|
| WiFi AP/STA、UDP、Web 配置、NVS、OTA | ESP32-C3 | 网络与配置网关 |
| 线路编码持久化（主机 9 组 / 从机 1 组） | ESP32-C3（NVS） | 唯一权威数据源 |
| 上电配置同步 | ESP32 → STM32 | STM32 只保留 RAM 副本 |
| 人数、方向、TD 计数 | STM32（主机采集 / 从机显示） | 运行态数据，不持久化 |
| 按键、设定态、光标、闪烁、循环显示 | STM32 本地 | 不经过 ESP32，保证本地响应 |
| 时间（DS1302） | STM32 | 网页校时由 ESP32 下发 `TIME_SET` |
| 显示渲染（LVGL/TFT）、点阵、数码管、LED | STM32 本地 | ESP32 不下发字符串或像素 |

---

## 2. 数据模型

### 2.1 线路编码

任务书中的“车号”是线路编码的 3 位数字部分（如“东101”的 `101`），不是车辆唯一 ID；同一线路的多个车辆使用相同编码。

```c
#define ROUTE_COUNT 9          /* AN1~AN9 */
#define COUNT_MAX   99         /* 人数/TD 计数上限，显示钳位 */
#define PREFIX_COUNT 9         /* 东 南 西 北 中 特 殊 功 能 */

typedef struct {
    uint8_t  prefix;           /* 0~8，对应“东南西北中特殊功能” */
    uint16_t line_no;          /* 000~999，显示为 3 位，如 101/315/985 */
} RouteCode_t;
```

压缩编码（配置传输/NVS 中使用）：

```c
/* code16 = (prefix & 0x0F) << 12 | (line_no & 0x03FF) */
static inline uint16_t route_code_pack(const RouteCode_t *c)
{
    return (uint16_t)(((uint16_t)(c->prefix & 0x0F) << 12) |
                      ((uint16_t)(c->line_no & 0x03FF)));
}

static inline RouteCode_t route_code_unpack(uint16_t v)
{
    RouteCode_t c;
    c.prefix  = (uint8_t)((v >> 12) & 0x0F);
    c.line_no = (uint16_t)(v & 0x03FF);
    return c;
}
```

默认值：`prefix = 0`，`line_no = 1`（显示 `0001`）。

### 2.2 配置数据结构

```c
typedef struct {
    uint32_t    version;               /* 每次修改递增，ESP32 维护 */
    RouteCode_t routes[ROUTE_COUNT];   /* 主机：9 组 */
} HostConfig_t;

typedef struct {
    uint32_t    version;
    RouteCode_t code;                  /* 从机：本机前缀+车号 */
    uint8_t     route;                 /* 1~9：对应主机 AN1~AN9 */
} SlaveConfig_t;
```

注意：

- 方向位由 K2 实时决定，**不存储**；
- 人数/TD 计数**不存储**，上电清零；
- 从机必须保存 `route`（1~9），否则掉电后不知道接收主机哪一路数据；
- 方向位、人数、时间都不进配置结构。

### 2.3 主机运行时状态

```c
typedef struct {
    HostConfig_t cfg;                      /* 从 ESP32 获取的 RAM 副本 */

    uint8_t waiting[ROUTE_COUNT];          /* 候车人数 0~99，发给从机/第2行 */
    uint8_t press_count[ROUTE_COUNT];      /* TD_1~TD_9 按键次数显示，0~99 钳位 */
    uint8_t dir;                           /* K2 实时值：0 顺时针 / 1 逆时针 */
    uint8_t online;                        /* 与 ESP32 链路/广播状态 */
    uint32_t last_sync_ms;                 /* 最近一次有效同步时间 */
} HostRuntime_t;
```

说明：任务书同时出现“按 ANn 人数 +1”和“TD_n：ANn 按下的次数”。目前保留 `waiting[]` 和 `press_count[]` 两个数组，清零逻辑只清 `waiting[]`；如果后续确认两者始终相同，再合并。

### 2.4 从机运行时状态

```c
typedef struct {
    SlaveConfig_t cfg;                     /* 从 ESP32 获取的 RAM 副本 */
    uint8_t dir_local;                     /* 本机 K2 方向位 */
    uint8_t dir_host;                      /* 收到的主机方向位 */
    uint8_t counts[ROUTE_COUNT];           /* 主机广播的 9 路人数 0~99 */
    uint8_t own_count;                     /* counts[cfg.route - 1] 的派生值 */
    uint8_t online;                        /* 最近有效帧未超时 */
    uint32_t last_rx_ms;                   /* 最近收到有效广播的毫秒时间 */
} SlaveRuntime_t;
```

### 2.5 UI 本地状态（不进协议、不进 NVS）

```c
typedef struct {
    uint8_t current_route;     /* 0~8：主机当前第2行/循环显示的线路 */
    uint8_t setting_mode;      /* 0 运行 / 1 设定 */
    int8_t  cursor;            /* 当前光标字段，-1 表示无 */
    uint8_t edit_route;        /* 设定态当前通道/线路 1~9 */
    uint8_t blink_phase;       /* 光标/人数闪烁相位 */
} UiState_t;
```

---

## 3. 持久化设计（ESP32 NVS）

### 3.1 存储内容

| 数据 | 存储位置 | 说明 |
|---|---|---|
| 主机 9 组 `{prefix, line_no}` + version | ESP32 NVS | 业务配置权威 |
| 从机 1 组 `{prefix, line_no, route}` + version | ESP32 NVS | 业务配置权威 |
| WiFi SSID/密码、AP 参数等 | ESP32 NVS | 网络自身配置 |
| 时间 | DS1302（STM32） | 掉电保存 |
| 人数/TD/方向 | 不持久化 | 上电默认值 |

### 3.2 NVS 记录格式

namespace：`bus_cfg`

- key `host_cfg`：`magic[4]="BUSH"` + `version(u32 LE)` + `packed[9](u16 LE)` + `crc32(u32 LE)`
- key `slave_cfg`：`magic[4]="BUSS"` + `version(u32 LE)` + `route(u8)` + `packed(u16 LE)` + `crc32(u32 LE)`

规则：

- 使用 `nvs_set_blob` / `nvs_get_blob`，不要存 JSON 字符串；
- CRC-32 覆盖记录中 CRC 字段之前的全部字节；
- 读取时 magic/CRC 校验失败 → 使用默认配置并重新写入；
- 修改配置时 `version + 1`，写 NVS 成功后再通知 STM32；
- OTA 分区表保留 `nvs` 分区，OTA 不擦除 NVS；
- 初始化时处理 `ESP_ERR_NVS_NO_FREE_PAGES` / `ESP_ERR_NVS_NEW_VERSION_FOUND`。

---

## 4. CRC-32 约定

统一采用 **CRC-32/ISO-HDLC（Ethernet/zlib）**：

| 参数 | 值 |
|---|---|
| width | 32 |
| poly | `0x04C11DB7`（反射实现 `0xEDB88320`） |
| init | `0xFFFFFFFF` |
| refin / refout | true / true |
| xorout | `0xFFFFFFFF` |
| 测试向量 | `"123456789"` → `0xCBF43926` |

实现约定：

- STM32、ESP32、PC 测试共用同一份 C 实现（查表或逐位均可），不依赖各平台不同的库默认值；
- 40 字节以内的帧在 72MHz F103 上计算耗时约几十微秒，远小于 115200 UART 传输时间；
- STM32F103 硬件 CRC 外设是固定 CRC-32 且仅支持 32 位字访问，与标准反射 CRC-32 不完全等价，帧校验推荐软件 CRC-32；如以后用于大块数据需做一致性验证；
- ESP32-C3 无独立 CRC 外设寄存器，可使用 `esp_rom_crc32_le/be`，但需统一首尾取反/字节序规则，或者直接使用同一份软件实现；
- **线上传输字节序统一大端**：CRC32 字段先高字节后低字节（`CRC3 CRC2 CRC1 CRC0`）。

校验覆盖范围统一为：**从帧第一个字节开始，到 CRC 字段之前的最后一个字节（含帧头、命令、序号、长度、数据；不含帧尾）**，具体每类帧见下。

---

## 5. UART 协议（STM32 ↔ ESP32-C3）

串口参数：115200 8N1。

### 5.1 帧格式（protocol v2）

原 `public_lib/protocol` 帧为 `AA55 CMD LEN DATA CHK16 0D0A`，本设计升级为：

```
偏移   长度   字段
0      2      SOF = 0xAA 0x55
2      1      CMD
3      1      SEQ        （帧序号，0~255 循环）
4      1      LEN        （DATA 长度，0~24）
5      LEN    DATA[LEN]
5+LEN  4      CRC32（大端，覆盖偏移 0 到 5+LEN-1）
9+LEN  2      EOF = 0x0D 0x0A
```

参数：

- `UART_PROTOCOL_FRAME_BUFFER_LEN = 40`（帧开销 11 字节，最大 payload = 40 - 11 = 29 字节）；
- `UART_PROTOCOL_RX_QUEUE_CAPACITY = 64`（内置接收队列容量；需 ≥ 帧缓冲长度且 ≤ `STATIC_QUEUE_MAX_CAPACITY`）；
- `CMD_ACK = 0xFF`（保留类型，与 `public_lib/protocol` 一致），ACK 帧 `DATA = [acked_cmd, result]`，`SEQ` 回显被 ACK 的 SEQ；协议层自动 ACK 的 `result = 0`，业务结果码（INVALID/VERSION_CONFLICT/BUSY）后续按需扩展；
- 接收端按状态机逐字节解析，校验失败/长度非法直接丢帧，不回调业务；
- 重复 SEQ 的帧由业务层按命令语义去重。

### 5.2 命令表

| CMD | 名称 | 方向 | LEN | DATA |
|---|---|---|---|---|
| `0x01` | `HOST_COUNTS` | 主机 STM32 → 主机 ESP32 | 10 | `dir(1) + waiting[9]` |
| `0x02` | `HOST_CLEAR` | 主机 ESP32 → 主机 STM32 | 3 | `route(1) + dir(1) + seq(1)`（seq 为源端请求序号） |
| `0x03` | `SLAVE_CLEAR_REQ` | 从机 STM32 → 从机 ESP32 | 2 | `route(1) + dir(1)`，使用帧 SEQ 作为请求序号 |
| `0x04` | `SLAVE_COUNTS` | 从机 ESP32 → 从机 STM32 | 10 | `dir(1) + counts[9]` |
| `0x10` | `CFG_GET` | STM32 → ESP32 | 0 | 请求当前配置 |
| `0x11` | `CFG_DATA` | ESP32 → STM32 | 23(主机)/7(从机) | 见 5.3 |
| `0x12` | `CFG_SET` | STM32 → ESP32 | 23(主机)/7(从机) | 本地按键保存请求写 NVS |
| `0x13` | `CFG_UPDATE` | ESP32 → STM32 | 23(主机)/7(从机) | 网页修改后主动推送 |
| `0x14` | `TIME_SET` | ESP32 → STM32 | 3 | `hour(1) + min(1) + sec(1)`（二进制，24h） |
| `0x7E` | `HEARTBEAT` | 双向 | 0/1 | 可选链路心跳 |
| `0xFF` | `ACK` | 双向 | 2 | `acked_cmd(1) + result(1)` |

说明：

- `HOST_COUNTS` 必须包含 `dir`（主机 STM32 从 K2 读取），解决 WK 版本 ESP32 侧 `g_dir` 恒为 0 的问题；
- `HOST_CLEAR` 带 `dir`，主机 STM32 校验是否与当前 K2 一致后再清零（方向不匹配时返回失败，是否严格执行可在业务层配置）；
- 从机清零：从机 STM32 生成 SEQ → 从机 ESP32 放入 UDP 清零帧 → 主机 ESP32 转发给主机 STM32 时保留该 SEQ → 清零成功后 ACK 原路返回，从机 STM32 收到同 SEQ 的 ACK 才结束重试。

### 5.3 配置负载

主机 CFG 负载（23 字节）：

```
version  u32 BE   4
count    u8       1     固定 9
codes[9] u16 BE   18    每个为 route_code_pack()
```

从机 CFG 负载（7 字节）：

```
version  u32 BE   4
route    u8       1     1~9
code     u16 BE   2     route_code_pack()
```

版本规则：

- ESP32 是配置权威，初始化默认 `version = 0`；
- 任何修改（网页或本地按键）后 `version + 1`；
- STM32 收到 CFG_DATA/CFG_UPDATE 时：CRC 已由帧校验保证；若 `version < 当前版本` 丢弃；若等于且内容相同则只回 ACK；若等于但内容不同视为冲突；
- STM32 本地按键修改后发送 `CFG_SET`，带上当前 version；ESP32 校验若本地 version 与其权威 version 不一致，返回 `VERSION_CONFLICT`，STM32 重新 `CFG_GET` 并提示重新操作；
- 配置应用必须原子：先复制到临时结构，校验通过后整体替换 RAM 中的 cfg，再更新 UI。

---

## 6. WiFi UDP 协议（主机 ESP32 ↔ 从机 ESP32）

| 项目 | 值 |
|---|---|
| 主机 AP SSID | `BUS-HOST`（可后续加 siteId） |
| 主机 IP | `192.168.4.1/24` |
| 端口 | `8888` |
| 广播地址 | `192.168.4.255` |
| AP `max_connection` | 至少 8（需求上限约 5 辆车 + 手机配置端） |

### 6.1 人数广播帧（主机 → 所有从机）

固定 **17 字节**：

```
0..1   SOF = AA 55
2      SEQ          （0~255 循环）
3      DIR          （0/1）
4..12  COUNTS[9]    （线路 1~9 人数 0~99，未按下为 0）
13..16 CRC32        （大端，覆盖字节 0..12）
```

- 每 500ms 广播一次；从机按 SEQ 去重/丢帧统计，连续 3s 无有效帧判离线；
- 广播是周期快照，不需要 ACK；丢帧由下一次广播恢复；
- 从机收到后原子替换 `counts[9]`，更新 `dir_host`/`last_rx_ms`，再通知 UI 重绘。

### 6.2 清零请求帧（从机 ESP32 → 主机 ESP32，单播）

固定 **10 字节**：

```
0..1   SOF = AA 55
2      CMD = 0xC0
3      ROUTE        （1~9）
4      DIR          （从机方向位）
5      SEQ          （从机请求序号，端到端保留）
6..9   CRC32        （大端，覆盖字节 0..5）
```

### 6.3 清零确认帧（主机 ESP32 → 从机 ESP32，单播）

固定 **11 字节**：

```
0..1   SOF = AA 55
2      CMD = 0xC1
3      ROUTE
4      DIR
5      SEQ
6      RESULT       （0=OK，1=方向不匹配，2=非法线路，3=总线忙）
7..10  CRC32        （大端，覆盖字节 0..6）
```

可靠性：

- 从机端对同一 `(route, dir, seq)` 最多重试 3~5 次，间隔 200~300ms；
- 主机端按 `(route, seq)` 去重，重复请求仍返回 ACK，不重复清零；
- 清零是幂等操作；主机广播中对应线路变为 0 可作为隐式确认；
- 主机 ESP32 收到请求后转 `HOST_CLEAR` 给主机 STM32，**收到 STM32 的 ACK 后**才回 UDP 确认；失败/超时回对应 RESULT。

---

## 7. 同步策略汇总

1. **配置同步**：ESP32 NVS 为权威；上电 `CFG_GET` → `CFG_DATA` → STM32 校验/应用 → ACK；修改走 `CFG_SET`/`CFG_UPDATE`，带 version 和 CRC，失败重试。
2. **人数同步**：周期全量快照 + SEQ；STM32 整体替换，不追加/不局部改；超过 3s 无帧显示离线，从机保留最后一次有效值或按需显示 `--`。
3. **清零同步**：端到端 SEQ + 重试 + 去重 + 确认；方向位随帧携带。
4. **本地 UI 不同步**：光标、设定态、闪烁、当前循环线路只在 STM32 本地变化。
5. **启动顺序**：STM32 不等死 ESP32：未收到配置时使用默认 `0001` 并显示“等待配置/同步中”，周期重试；ESP32 启动后推送当前配置；ESP32 重启/OTA 后走全量同步。
6. **错误恢复**：任何一端复位后，先发 `CFG_GET`/全量快照恢复；不能依赖“上次已经同步过”的假设。

---

## 8. 待确认的需求歧义

在编码前需要确认：

1. **方向位是否过滤**：主机 K2 与从机 K2 不一致时，从机是否应忽略广播人数、禁止清零？（建议：保留 `dir_local`/`dir_host` 字段，清零请求带 dir 校验，过滤策略由需求确认。）
2. **TD_n 与候车人数关系**：两者是否始终相同？清零时是否同时清 TD_n？（当前按两个数组设计，清零只清 `waiting[]`。）
3. **前缀空格**：是否需要在 9 个汉字之外增加“空白”前缀（索引 9）？
4. **从机配置入口**：第一阶段从机仍用按键设定，还是需要 Web 配置从机？Web 配置从机需要额外的连接/身份方案。
5. **时间权威**：DS1302 作为最终时间源，还是保持像 WK 那样的软件时钟 + DS1302 掉电保存？

---

## 9. PC 单元测试清单（实现前先写）

- CRC-32：空数据、`"123456789"` → `0xCBF43926`、分段增量计算与一次计算一致；
- UART 帧：组帧/解析、缺帧尾、错误 CRC、SEQ 255→0、长度 0/最大长度；
- 配置：`CFG_GET/CFG_DATA/ACK`、默认配置、version 递增、旧版本丢弃、`CFG_SET` 版本冲突、重试；
- UDP 广播：SEQ 回绕、丢帧、重复帧、乱序帧、3s 离线判定；
- 清零：请求重试、重复到达幂等、方向不匹配拒绝、ACK 丢失后重复请求；
- 解析器边界：逐字节喂入、任意分片、粘包/残帧。
