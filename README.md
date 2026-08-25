# ESP32-S3 T-Box Telematics Gateway

面向车联网演示系统的 **ESP32-S3 T-Box**：接收 STM32F407 车辆仪表/网关的 UART 车况帧，解析速度、SOC、转速、电压、电流和车辆状态，并通过 Wi-Fi + MQTT 上报，同时通过 BLE 向手机或调试端广播实时数据。

## 技术亮点

- **边缘网关数据链路**：UART 帧接收、校验、解析与缓存管理，连接车端 MCU 和云/移动端。
- **多协议通信**：Wi-Fi Station、MQTT 发布/订阅、BLE GATT Read/Notify/Write 服务并行运行。
- **数据建模**：把车端二进制状态帧归一为遥测 JSON，并同步生成紧凑 BLE 负载。
- **安全的开源配置**：公开仓库仅包含 `secrets.example.h`；实际网络凭据在 Git 忽略的 `include/secrets.h` 中。

## 系统架构

```text
STM32F407 dashboard/gateway
        │ UART1, 115200, 0xAA 0x55 framed protocol
        ▼
ESP32-S3 T-Box ── Wi-Fi ── MQTT broker
        └────────────────── BLE GATT client
```

| 数据接口 | 内容 |
|---|---|
| UART 上行 | 速度、SOC、转速、驾驶状态、模式、电压、电流、故障等车况字段 |
| MQTT | `cheji/telemetry` 上报，`cheji/command` 订阅 |
| BLE | 服务 UUID `4fafc201-1fb5-459e-8fcc-c5c9c331914b`，支持读取与通知 |

## 接线

所有逻辑侧使用 3.3 V 且必须共地。

| ESP32-S3 | STM32F407 | 方向 | 用途 |
|---|---|---|---|
| GPIO17 (RX) | PA9 (TX) | F407 → T-Box | 接收车辆 UART 帧 |
| GPIO18 (TX) | PA10 (RX) | T-Box → F407 | 预留回传/控制通道 |
| GND | GND | 双向参考 | 必须共地 |

串口为 `115200, 8N1`。使用 USB 与 PC 连接可查看调试日志并进行烧录。

## 构建与运行

```powershell
pio run -e rymcu-esp32-s3-devkitc-1
pio run -e rymcu-esp32-s3-devkitc-1 -t upload
pio device monitor -b 115200
```

首次使用网络功能前：

```powershell
Copy-Item .\include\secrets.example.h .\include\secrets.h
```

然后仅在本机 `include/secrets.h` 中填入 Wi-Fi 信息。不要提交、截图或上传该文件。

## 验证路径

1. 烧录后确认串口输出 Wi-Fi、BLE 与 MQTT 初始化日志。
2. 从 F407 侧发送合法 `0xAA 0x55` 车况帧，观察 T-Box 输出的解析字段与原始帧。
3. Wi-Fi 连通后观察 `[MQTT] Pub`，在 Broker 订阅 `cheji/telemetry` 核对 JSON 字段。
4. 使用 BLE 扫描到 `CHEJI-TBOX` 后订阅特征通知，核对速度、SOC、转速与车辆状态。

完整交接、失效处理与测试清单见 [docs/HANDOVER.md](docs/HANDOVER.md) 和 [docs/VALIDATION.md](docs/VALIDATION.md)。

## 项目结构

| 文件 | 职责 |
|---|---|
| `src/main.cpp` | UART 组帧、MQTT、BLE、Wi-Fi 与主循环 |
| `include/secrets.example.h` | 可公开的本地 Wi-Fi 配置模板 |
| `test/test_no_plaintext_credentials.py` | 防止真实 Wi-Fi 凭据进入 Git 的检查 |
| `platformio.ini` | ESP32-S3、Arduino 和 PubSubClient 构建配置 |

## 简历项目描述

**ESP32-S3 车联网 T-Box 网关**：设计 UART 二进制车况协议解析与校验链路，将车辆状态同时接入 Wi-Fi/MQTT 云端通道和 BLE 移动端通道；实现遥测 JSON 上报、GATT 通知与本地凭据隔离，完成嵌入式网关多协议协同。
