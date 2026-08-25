# T-Box 验证清单

```powershell
pio run -e rymcu-esp32-s3-devkitc-1
python .\test\test_no_plaintext_credentials.py
```

| 场景 | 操作 | 通过判据 |
|---|---|---|
| UART 协议 | 发送合法车况帧 | T-Box 打印正确的帧长度和字段，不丢失后续帧。 |
| 校验失败 | 故意破坏校验字节 | 该帧被丢弃，不污染后续有效帧。 |
| Wi-Fi | 配置本地 `secrets.h` | 获得有效 IP；公开仓库仍不含凭据。 |
| MQTT | 订阅 `cheji/telemetry` | 每秒收到包含 speed、soc、rpm、volt、curr 的 JSON。 |
| BLE | 订阅通知特征 | 手机端收到状态更新，断连后设备重新广播。 |

硬件测试应保留串口日志、Broker 消息或 BLE 截图作为实测证据；本清单不把未执行的网关/云端联调标记为通过。
