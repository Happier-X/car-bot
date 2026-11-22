# 局域网控制接口镜像 lan-api-20261122-03

- 日期：2026-11-22
- 固件仓库提交：`496bffa`（feat(car-robot): add LAN HTTP and UDP control API）
- 目标板：car-robot（ESP32-S3-N16R8，16MB Flash）
- 开关：`CAR_ROBOT_ENABLE_WIFI=1`、节日测试宏=0、音量固定 80
- 状态：已构建并冻结；烧录与真机验收见 `VERIFICATION.md`

## 相对 02 的改动

1. `CarRobotBoard::SetPowerSaveLevel()` 固定为 `PERFORMANCE`（`WIFI_PS_NONE`）。
   原因：`WIFI_PS_MAX_MODEM` 下 UDP 广播发现包收不到，单播 HTTP 也要等下一次唤醒，实测首字节约 1.5 s、总耗时约 2.7 s。
2. `OPTIONS` 响应补 `application/json; charset=utf-8`，不再回落到 `text/html`。

## 构建证据

```text
CHILD_EXIT_CODE=0
BUILD_COMPLETE=True
STDERR_BYTES=0
STDERR_LINES=0
Project build complete.
```

- app `xiaozhi.bin`：2,656,992 B（0x288AE0）；ota_0 分区 4,128,768 B，余 1,471,776 B（35.6%）。
- assets `generated_assets.bin`：4,793,655 B。
- bootloader：16,736 B；partition-table：3,072 B；ota_data_initial：8,192 B。

## SHA256

- `xiaozhi.bin`：`1cc50fc8e5e7ce19b63f4043aef05d4db760b67ce4ce9c80661bfbaaa9d412bf`
- 其余见 `SHA256SUMS.txt`。

## 烧录偏移

| 偏移 | 文件 |
|---|---|
| `0x0` | `bootloader.bin` |
| `0x8000` | `partition-table.bin` |
| `0xd000` | `ota_data_initial.bin` |
| `0x20000` | `xiaozhi.bin` |
| `0x800000` | `generated_assets.bin` |

不做全片擦除；不碰 NVS 凭据 / eFuse。
