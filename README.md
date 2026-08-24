# ESP32-S3 T-Box Telematics Gateway

ESP32-S3 vehicle telematics node providing Wi-Fi, MQTT and BLE connectivity.
It receives vehicle data over UART1 from the STM32F407 dashboard and publishes
telemetry while accepting remote commands.

## Build

```powershell
platformio run -e rymcu-esp32-s3-devkitc-1
```

## Local Wi-Fi configuration

Copy `include/secrets.example.h` to `include/secrets.h`, then set the local
Wi-Fi credentials. `secrets.h` is intentionally ignored by Git and must never
be committed.

UART pins: GPIO17 receives from F407 PA9; GPIO18 transmits to F407 PA10.
