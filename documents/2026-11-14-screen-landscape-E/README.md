# LANDSCAPE-E · D已验证后改软件转置的横屏版

**2026-11-14 上屏结果：转置生效（竖向等宽色条、无绿边、无撕裂），但整体方向差了 180°。** 实测红角标落在显示区右下（水平白线下方），而代码中角标在逻辑左上；若是纯 x 镜像应落在右上。因此属 180° 旋转，修正版见 `2026-11-14-screen-orient-F/`（`ORIENT 0→1` 并增加黄色角标）。E 的哈希与文件保持原样，仅记录结论；分析见 `documents/materials/2026-11-14-screen-E-review/analysis.md`。

E在已验证的D基础上，把画面恢复成横屏 502×410。转置在内存缓冲里完成，面板仍是原生 410×502 窗口、gap=22：不依赖 MADCTL 的硬件换轴位。

## 与D的差异

- 新增逻辑画布 502×410 与映射函数 `logical_from_native()`：每个原生像素反查出对应的横屏坐标，图案按横屏坐标绘制。
- 新增 `ORIENT`（0=顺时针90°、1=逆时针90°）与 `MIRROR_LOGICAL_X` 两个编译期开关；默认 `ORIENT 0`、镜像关闭，用来适配装配方向。
- 图案尺寸改为横屏：色条沿横屏x等宽、框与十字按 502×410、红角标留在横屏左上。
- 保留D已验证的 `set_gap(22,0)`、四个未用数据脚 `-1`、阶段日志、BAND16、10MHz、RGB565字节交换、初始化与全部活动引脚。
- 未改 CO5300 驱动、IDF 或 A/D 的原文件。`source-change-vs-D.diff` 为全部改动。

## 映射的离线验证

对所有 410×502 原生像素执行同一映射函数：

- 结果全部落在 502×410 画布内，覆盖 205820 个逻辑像素，与 502×410 完全一致，无重叠无遗漏。
- 八条色带的横屏宽度为 63,63,63,62,63,63,63,62，最大差 1 像素。
- 逻辑边框像素数 10800，与解析值 2·(6·502)+2·(6·410)−4·36 完全相等，说明四条边框在转置后都完整存在。
- 红角标映射到原生列 358..397、行 12..51，即转置后的横屏左上角。

这是对映射的算术验证，不是对屏幕的验证。

## 构建与产物

- ESP-IDF v6.1，真实子进程ExitCode=0，脚本BUILD_RC=0。
- 应用大小：240032字节；SHA256：`f4b4191a76bed78b2e7e735bfd4a2d3a80a4f8e1f0a98329ac1e643b8ab32db1`。
- 镜像头/校验见image-info.log；A/D/E实际哈希比较见manifest.json的comparison。

|偏移|包内文件|字节数|实际SHA256|
|---|---|---:|---|
|0x0|firmware\bootloader.bin|22560|`f38bb86353a78ce0fe2035c7bfe88d9dab7cb8850c0d2cb0110674a383d50b04`|
|0x8000|firmware\partition-table.bin|3072|`7f00b6c042a89b15b0cac534f82ed988caf29278ff5700b0c511eb1b5bb7c820`|
|0x10000|firmware\screen-test.bin|240032|`f4b4191a76bed78b2e7e735bfd4a2d3a80a4f8e1f0a98329ac1e643b8ab32db1`|

## 来源会话执行时（本任务未运行）

现场 bootloader 已能启动 D，通常只需写应用：

```powershell
& 'C:\Espressif\tools\python\v6.1\venv\Scripts\python.exe' -I -m esptool --chip esp32s3 --port COM6 --baud 115200 --before default-reset --after hard-reset write-flash 0x10000 'C:\esp\screen-test-native-landscape-E\build\screen-test.bin'
$flashRc = $LASTEXITCODE
Write-Output "FLASH_RC=$flashRc"
```

不执行 erase-flash 或 eFuse 操作。

## 上屏判定

1. 启动日志应为 `LANDSCAPE-E`，并显示 logical=502x410 orient=0 mirror=0。
2. 以面板实际装配方向看：图像应在横屏下正立；八条色带应为竖向等宽、红在横屏左侧。
3. 红角标应位于横屏左上角。若它在右上，改 `MIRROR_LOGICAL_X` 为1；若整幅上下颠倒或旋转180°，改 `ORIENT` 为1并重新编译。
4. 底部/侧边青绿带应继续不存在；框页四边白框与十字应连续并抵到圆角。
5. 纯色页整屏铺满，切换瞬间的边缘窄条属正常过渡，不作为失败判据。

这些开关只是适配方向，不是新故障参数；改动后应重新构建，不要与 gap、时钟或初始化一起改。

## 尚未解决/未验证

- 本屏仍缺供应商初始化与窗口原始资料，E 只解决方向与已确认的列偏移。
- 长时间稳定性、亮度、触摸（CST9217）与热表现均未测。
- ORIENT 默认值依据“面板横放”的常见装配，实际需以红角标确认。
