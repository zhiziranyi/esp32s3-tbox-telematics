# ESP32-S3 T-Box 交接文档

更新时间：2026-08-25  
配套项目：`stm32f407-vehicle-dashboard` 与 `stm32f103-vehicle-ecu`

## 1. 运行模型

T-Box 是车端到网络侧的演示网关，不直接控制电机。它持续读取 UART1 的 `0xAA 0x55 CMD LEN DATA... CHK` 帧，校验后提取车况字段，周期性发布 MQTT 遥测，并把紧凑状态写入 BLE Notify 特征。

## 2. 发布协议与配置边界

- MQTT Broker、端口、主题定义在 `src/main.cpp`，默认用于开发演示；部署前应替换为受控 Broker、认证和 TLS 通道。
- `include/secrets.h` 是本机私有配置，绝不应进入 Git；克隆仓库后复制公开模板生成它。
- BLE GATT 当前用于状态通知和调试，远程控制特征应在接入真实执行机构前补充鉴权、命令解析、范围校验和故障策略。

## 3. 故障处理

| 现象 | 检查顺序 |
|---|---|
| 无 UART 数据 | 检查 PA9→GPIO17、共地、115200 和帧头/校验。 |
| Wi-Fi 失败 | 检查本机 `include/secrets.h`；不应修改公开模板或把密码写进源码。 |
| MQTT 未连接 | 检查网络出口、Broker 地址与端口；串口仍应能显示 UART 解析。 |
| BLE 不可见 | 观察 `CHEJI-TBOX` 广播日志，确认手机蓝牙权限与距离。 |

## 4. 公开仓库准则

提交源码、协议说明和验证记录；不提交真实 Wi-Fi 密码、云端令牌、私有 Broker 凭据或 `.pio/` 构建产物。
