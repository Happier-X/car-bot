# NATIVE-DIAG-C · A基线的未用数据脚修正与定位日志

**已编译及校验，尚未烧录、尚未上板验证。本任务未打开串口或复位。**

C只修正未使用data4..7的GPIO0额外路由，并帮助定位图案提交与传输完成；不宣称绿条、白线或黑屏已修复。

**2026-11-14 后续：A上屏视频已撤回“稳定纯蓝持续白线”的判断，并在白色页测得未写入区约17–20个原生列。据此另有候选D（C + 单一变量 `set_gap(22,0)`），D 已包含 C 的全部修正与日志；两者都在时优先验证 D，不必先刷 C。视频证据见 `documents/materials/2026-11-14-screen-A-video-review/video-review.md`。**

现场最新：B烧录后曾黑屏，只恢复A应用仍黑，完整断电后用户确认亮屏；B冷启动未知，不能单独归因B。目前来源说明为A应用+B bootloader。

## 变更

- 工程：`C:\esp\screen-test-native-diag-C`，从保留A独立复制。
- 只改main/screen_main.c：显式data4/5/6/7=-1，加入图案begin/drawn和首块submit/returned/completion主任务日志，启动标识NATIVE-DIAG-C。diff新增12行、净增8行。
- 保留A的410×502、BAND16、gap0,0、方向、10MHz、RGB565交换、init/延时、亮度、图案/停留时长和所有实际接线GPIO。未改IDF或CO5300驱动。
- A源码/应用哈希不变。`source-change.diff`可逐行核对，`source/`为候选源文件及sdkconfig。

## 实际构建与产物

- ESP-IDF v6.1，真实子进程ExitCode=0，脚本BUILD_RC=0；链接、镜像生成及分区容量检查完成。
- 应用大小：239936字节。应用SHA256：`85d13c2ca8466a4c953f281769666aeb65ba290914ef4abab1b745257fdc096c`。
- esptool image-info检查结果见image-info.log；构建stdout/stderr分别留档。
- 首次完整构建被工具10分钟后台时限停止；确认无遗留进程后延长时限、沿用中间文件继续增量构建，以上ExitCode指最终完成的这一轮。
- IDF Kconfig/CMake提示保留在日志，不因产物存在就忽略退出状态。

|偏移|包内文件|实际字节数|实际SHA256|
|---|---|---:|---|
|0x0|firmware\bootloader.bin|22560|`4b711c66c7e4960f0ed07c69db53d2fad6158c329b8c01d03318b33d7df77766`|
|0x8000|firmware\partition-table.bin|3072|`7f00b6c042a89b15b0cac534f82ed988caf29278ff5700b0c511eb1b5bb7c820`|
|0x10000|firmware\screen-test.bin|239936|`85d13c2ca8466a4c953f281769666aeb65ba290914ef4abab1b745257fdc096c`|

A/B/C各bootloader与partition的真实哈希比较见manifest.json的comparison；所有“相同/不同”均由本次字节SHA计算，不能默认新构建bootloader等于旧版。

## 来源会话安排下一次验证时

如果来源保持当前已能启动A的bootloader与已核对相同的partition，只写C应用可减少本轮改变范围。以下是应用单文件命令，本任务没有运行：

```powershell
& 'C:\Espressif\tools\python\v6.1\venv\Scripts\python.exe' -I -m esptool --chip esp32s3 --port COM6 --baud 115200 --before default-reset --after hard-reset write-flash 0x10000 'C:\esp\screen-test-native-diag-C\build\screen-test.bin'
$flashRc = $LASTEXITCODE
Write-Output "FLASH_RC=$flashRc"
```

本包也提供完整三文件备份；若来源确需写三文件，使用表中C版本的偏移和哈希，不能混用后称为整套C。不执行erase-flash或eFuse。

## 观察标准

先确认NATIVE-DIAG-C标识、额外GPIO0警告是否消失，再看每个图案与首块的日志是否持续推进；完整解释与期待的颜色序列见[日志指南](diagnosis-and-log-guide.md)。PATTERN drawn仅表示主机侧传输完毕，不证明面板图像正确。

纯色与框十字仍按A顺序循环。记录是否完整断电启动，分别观察绿条、纯蓝白线、框十字连续性；视觉结果仍需来源与用户确认。
