# NATIVE-GAP22-D · 单变量检验写入窗口列偏移

**2026-11-14 更新：D 已由来源会话烧录并经实物视频验证通过。** 本任务未操作串口或烧录，只复核了视频帧。

验收证据（视频 `4454d0ac…b7e.mp4`，18.54 秒）：白页、绿页、蓝页、红页、黑页及框页的底部青绿色带全部消失，画面抵到玻璃圆角边缘；八色条等宽铺满；未见跑到对侧的新边带；框页白框与十字连续。串口日志确认运行 NATIVE-GAP22-D、gap=22,0、IO4..7=-1，首块提交/返回/完成正常，整页约0.34秒。

因此“有效区列起点偏移约二十列、22 可对齐”的假设在本屏成立。抽帧与来源帧保存在 `documents/materials/2026-11-14-screen-D-verified/`。这不代表初始化、供电或长时间稳定性问题都已排除。

## 依据

A上屏视频显示：稳定纯色页没有持续白线（此前“蓝底持续双白线”的判断已撤回）；切换帧的窄条是分带刷新过渡；但底部绿带在蓝、白、黑和框页稳定停留时都持续存在。按白色页测量，未写入区约占有效宽度的 17–20 个原生列。

因此提出：面板有效区的列起点可能不在 RAM 第0列，而是偏移约二十列。写入 0..409 时，早端内容被裁、晚端约二十列从未写过，正好表现为视频里的现象。

22 是偶数、在该尺寸面板中常见，也落在测量区间的上沿；但视频不能证明偏移恰好是22，D 就是用来判定这一点的实验。

## 变更（相对C，只有一行功能代码）

- `esp_lcd_panel_set_gap(s_panel, 0, 0)` → `esp_lcd_panel_set_gap(s_panel, 22, 0)`；日志标识改为NATIVE-GAP22-D，注释更新。
- 保留C的 data4..7=-1 与图案/首块阶段日志；保留A的410×502、BAND16、方向、10MHz、RGB565交换、init、亮度、图案与停留时长。
- 未改CO5300驱动、IDF或A原件。`source-change-vs-C.diff` 是全部改动。

## 构建与产物

- ESP-IDF v6.1，真实子进程ExitCode=0，脚本BUILD_RC=0。
- 应用大小：239936字节；SHA256：`c683cee3eccf0bef8409a6fbd36b95c5d83635c8d4c82bb4d529374c8b990115`。
- 镜像头部/校验见image-info.log；A/B/C/D 各镜像实际哈希比较见manifest.json的comparison。

|偏移|包内文件|字节数|实际SHA256|
|---|---|---:|---|
|0x0|firmware\bootloader.bin|22560|`f6a1d54ee8311082d4183e0b57c5b692545073ede1d22ab6141739a798300119`|
|0x8000|firmware\partition-table.bin|3072|`7f00b6c042a89b15b0cac534f82ed988caf29278ff5700b0c511eb1b5bb7c820`|
|0x10000|firmware\screen-test.bin|239936|`c683cee3eccf0bef8409a6fbd36b95c5d83635c8d4c82bb4d529374c8b990115`|

## 来源会话执行时（本任务未运行）

现场bootloader须能与D应用配合；若沿用当前已能启动A的bootloader，只写应用：

```powershell
& 'C:\Espressif\tools\python\v6.1\venv\Scripts\python.exe' -I -m esptool --chip esp32s3 --port COM6 --baud 115200 --before default-reset --after hard-reset write-flash 0x10000 'C:\esp\screen-test-native-gap22-D\build\screen-test.bin'
$flashRc = $LASTEXITCODE
Write-Output "FLASH_RC=$flashRc"
```

本包同时保留完整三文件及其各自哈希，供来源选择；不要混用不同版本文件后称为整套D。不执行erase-flash或eFuse。

## 判定标准

完整看一轮，区分稳定页与切换帧：

- 绿带消失、八条色带等宽、十字回到正中：22 与本屏一致，可继续做横屏；这不是D已修好全部问题的证明，仍需长时间稳定性与其它页验证。
- 绿带变窄未消失：真实偏移大于22，按剩余比例增加，仍只改这一个变量。
- 绿带跑到另一侧或变宽：方向或数值不对，回退，不叠加第二参数。
- 绿带消失但出现新异常：停止叠加，保留照片和日志。

切换瞬间的窄条残影即使存在，也不作为D失败判据，因为那不是本次要检验的边带。
