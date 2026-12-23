# 当前架构与数据流程图

> 工具：Mermaid（GitHub Markdown 原生渲染，VS Code 可用 Markdown Preview Mermaid 插件预览）
>
> 对应代码：
> - `Common/Station/` 站点索引双链表
> - `Common/Route/` 路线与路径索引双链表
> - `Common/Config/` 配置校验与快照序列化
> - `Common/Command/` 应用层命令帧类型与 payload 编解码
> - `Lib/Protocol/` UART protocol v2 帧、SEQ、CRC-32、ACK/重传

---

## 1. 系统总体结构

```mermaid
flowchart LR
    subgraph HOST["站点主机"]
        H_STM32["STM32F103RCT6<br/>矩阵键盘 / 人数输入<br/>TFT + LVGL<br/>DS1302 时间"]
        H_ESP["ESP32-C3<br/>NVS 配置权威<br/>Web / 云平台<br/>AP + UDP 广播"]
    end

    subgraph VEHICLE["车辆从机"]
        V_ESP["ESP32-C3<br/>WiFi 扫描<br/>路线约束选 AP<br/>STA + UDP 接收"]
        V_STM32["STM32F103RCT6<br/>TFT + LVGL<br/>数码管 / 点阵<br/>K1 清零"]
    end

    H_STM32 <-->|"UART1 protocol v2"| H_ESP
    H_ESP <-->|"WiFi / UDP / HTTP"| V_ESP
    V_ESP <-->|"UART1 protocol v2"| V_STM32
```

职责原则：

- ESP32：网络、配置持久化、路线约束、Web/云、OTA；
- STM32：本地输入、实时人数、方向、时间、UI 渲染；
- 两边只传结构化数据，不传显示字符串或像素。

---

## 2. 配置数据结构

```mermaid
flowchart TD
    S["Station_List_t 全局唯一<br/>node[32] + head/tail/count"]
    SN["Station_Node_t<br/>id / name / AP_name / AP_password / IP<br/>prev_index / next_index / isValid"]
    R["Route_List_t<br/>node[8] + head/tail/count"]
    RN["Route_Node_t<br/>id / name<br/>prev_index / next_index / isValid"]
    RP["Route_Path_t<br/>node[20] + head/tail/count"]
    RPN["Route_Path_Node_t<br/>station_id / prev_index / next_index / isValid"]

    S --> SN
    R --> RN
    RN --> RP
    RP --> RPN
    RPN -.->|"按 station_id 引用"| S
```

关系说明：

```text
Station_List  保存站点详细信息，全局一份
Route_List    保存路线列表
Route_Path    只保存 Station_ID 顺序
路线路径      多对多引用全局站点，不复制站点信息
```

---

## 3. 配置校验、序列化与同步

```mermaid
flowchart LR
    A["Station_List<br/>Route_List"] --> B["Config_Validate<br/>ID唯一 / 站点存在 / 路径不重复"]
    B -->|"失败"| B0["返回 0 / false"]
    B -->|"通过"| C["Config_Serialize<br/>magic + format_version + config_version<br/>站点表 + 路线表 + CRC32"]
    C --> D["NVS blob"]
    C --> E["UART命令帧<br/>CFG_DATA 摘要"]
    D --> F["Config_Deserialize<br/>CRC校验 + 重建链表"]
    E --> G["Command_CfgData_Decode<br/>路线ID + 名称摘要"]
```

配置快照格式：

```text
[magic:2][format_version:1][config_version:4][station_count:1]
  stations...
[route_count:1]
  routes...
[crc32:4]
```

---

## 4. protocol v2 收发流程

### 4.1 发送

```mermaid
flowchart LR
    APP["业务层<br/>构造结构体"] --> CMD["Command_xxx_Encode<br/>生成 payload"]
    CMD --> PROTO["Uart_Protocol_Transmit_Frame<br/>分配/使用SEQ"]
    PROTO --> FRAME["组帧<br/>H1 H2 CMD SEQ LEN PAYLOAD CRC32 T1 T2"]
    FRAME --> UART["UART1<br/>阻塞发送 / DMA"]
    PROTO --> WAIT["停等等待ACK<br/>超时重传同一帧/同一SEQ"]
```

### 4.2 接收

```mermaid
flowchart LR
    UART["UART1 接收<br/>DMA+IDLE / 事件队列"] --> BYTES["字节流"]
    BYTES --> PARSER["protocol 状态机<br/>H1 -> H2 -> CMD -> SEQ -> LEN -> PAYLOAD -> CRC -> T1 -> T2"]
    PARSER --> CRC{"CRC32 校验"}
    CRC -->|"失败"| DROP["丢弃帧"]
    CRC -->|"通过"| ACK["自动回复ACK<br/>相邻重复帧只重发ACK"]
    ACK --> CB["on_frame(frame_type, frame_seq, payload, frame_len)"]
    CB --> DISP["switch(frame_type)"]
    DISP --> DECODE["Command_xxx_Decode<br/>校验payload长度"]
    DECODE --> BIZ["业务处理<br/>更新配置/人数/时间/UI"]
```

### 4.3 callback 里放什么

```text
on_frame 只做三件事：
1. 按 frame_type 分发；
2. 调用对应 Command_xxx_Decode(payload, frame_len, &cmd)；
3. 把解析结果更新到应用状态（配置摘要、人数、在线状态、DS1302时间等）。
```

业务处理示例：

```text
CMD_CFG_DATA        -> CfgData_Decode  -> 更新路线摘要 / 刷新UI
CMD_COUNTS_UPDATE   -> CountsUpdate_Decode -> 更新人数、方向、在线状态
CMD_CLEAR_REQ       -> Clear_Decode    -> 清零对应路线
CMD_NET_STATUS      -> NetStatus_Decode -> 更新WiFi/RSSI/连接状态
CMD_TIME_SET        -> TimeSet_Decode  -> 写DS1302
CMD_LINK_HEARTBEAT  -> payload为空，刷新ESP32在线时间
```

应用层命令编号：

```text
0x01 CFG_GET           0x02 CFG_DATA
0x03 CFG_SET_REQ       0x04 CFG_SET_ACK
0x10 COUNTS_REPORT     0x11 COUNTS_UPDATE
0x12 CLEAR_REQ         0x13 CLEAR_FORWARD     0x14 CLEAR_DONE
0x20 NET_STATUS        0x21 LINK_HEARTBEAT
0x30 TIME_SET          0x31 TIME_REPORT       0x32 SYSTEM_STATUS
0xFF 协议层 ACK 保留
```

---

## 5. 车辆 AP 选择与路线约束

```mermaid
flowchart TD
    SCAN["ESP32 扫描周边 AP"] --> LOOKUP["查全局 Station_List<br/>按SSID得到station_id"]
    LOOKUP --> FOUND{"站点存在?"}
    FOUND -->|"否"| IGNORE["忽略"]
    FOUND -->|"是"| ROUTE{"该 station_id 在<br/>本车 Route_Path 中?"}
    ROUTE -->|"否"| IGNORE
    ROUTE -->|"是"| SCORE["按 RSSI / 下一站 / 历史评分"]
    SCORE --> CONNECT["连接站点 AP"]
    CONNECT --> REPORT["上报 route_id"]
    REPORT --> COUNTS["接收本路线人数/清零等业务"]
    COUNTS --> UART["通过 UART 发给 STM32 渲染"]
```

---

## 6. 心跳与在线检测

```mermaid
sequenceDiagram
    participant ESP as ESP32
    participant MCU as STM32

    loop 每 1 秒
        ESP->>MCU: LINK_HEARTBEAT (CMD 0x21)
        MCU-->>ESP: protocol ACK (CMD 0xFF, 回显SEQ)
    end

    Note over ESP,MCU: 3 秒内无有效帧 -> 标记对方离线
    Note over MCU: STM32 上电主动发 CFG_GET，ESP32 回 CFG_DATA
```
