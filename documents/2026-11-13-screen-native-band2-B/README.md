# NATIVE-BAND2-B · A的两行分带诊断候选

**2026-11-14 最新现场状态：来源烧录B后曾反馈黑屏；随后只恢复A应用仍黑，完整断电再上电后用户确认亮屏。B冷启动尚未单独验证，不能认定B固件单独导致黑屏。** 不重复刷B；B保留为历史诊断对照。当前设备由来源说明为A应用+B bootloader，不称整套A。本排查任务未操作串口或烧录。下文原烧录命令仅供追溯。后续核对见 `2026-11-14-B-black-screen-review.md`。

## 唯一功能参数变化

相对 A，只将 `main/screen_main.c` 中 `BAND` 从16改为2，并更新候选注释/启动日志。`source-change.diff` 可核对。其它 GPIO、图案和时序、410×502、gap=0,0、swap/mirror=false、初始化、RGB565字节交换、10MHz时钟、单缓冲和DMA回调等待全部不变。

每块数据从13,120字节变为1,640字节，低于IDF每DMA描述符4,092字节；一共251个固定2行块。A每正常16行块需4个DMA描述符，末块6行需2个。IDF本来就支持A的多描述符传输，不能因B采用单描述符就反推驱动缺陷。B仅检验碎片是否随块高/窗口刷新改变。

## 构建与校验

- ESP-IDF v6.1，1087/1087完成链接、镜像生成和分区容量检查；**BUILD_RC=0**。
- 应用镜像239,408字节(0x3A730)，1MB应用分区剩余77%。
- esptool image-info确认ESP32-S3、DIO、16MB、80MHz；checksum与validation hash均valid。
- 应用SHA256：`2ee8baac2430fa919299af348acbd1090a41c0644d61aedf037fae07056d7583`。
- A应用SHA256仍为`a8fbf2430d42200313329425f910aea1a8813428fc29893d0d435158ee03cfac`；A源码37个C/H/TXT/YML文件校验不变。更正先前比较表述：A/B partition table相同，bootloader镜像不同（各自SHA见manifest）；没有修改A的bootloader文件。
- stderr含已见过的IDF Kconfig提示和IDF内部CMake组件依赖警告，构建未失败。详细日志分列保存在本目录。

`manifest.json`列出镜像SHA、大小和精确烧录偏移；`source/`为源码和sdkconfig。B固件：

- `0x0`：`C:\esp\screen-test-native-band2\build\bootloader\bootloader.bin`
- `0x8000`：`C:\esp\screen-test-native-band2\build\partition_table\partition-table.bin`
- `0x10000`：`C:\esp\screen-test-native-band2\build\screen-test.bin`

若来源会话安排COM6验证，可在PowerShell运行（这会实际打开COM6、复位并写入固件；本任务未运行）：

```powershell
& 'C:\Espressif\tools\python\v6.1\venv\Scripts\python.exe' -I -m esptool --chip esp32s3 --port COM6 --baud 115200 --before default-reset --after hard-reset write-flash --flash-mode dio --flash-size 16MB --flash-freq 80m 0x0 'C:\esp\screen-test-native-band2\build\bootloader\bootloader.bin' 0x8000 'C:\esp\screen-test-native-band2\build\partition_table\partition-table.bin' 0x10000 'C:\esp\screen-test-native-band2\build\screen-test.bin'
$flashRc = $LASTEXITCODE
Write-Output "FLASH_RC=$flashRc"
```

完整图案与测试时长保持和A相同，详见[排查证据](diagnosis.md)。优先比较纯蓝停留时两条白线是否还存在、黑/框十字期间碎片是否改变，以及底部青绿色带是否仍在。分带变化只能说明现象对写入块策略敏感；照片未标阶段，不能单凭单帧认定根因。若B无改善，不叠加偏移或init修改。
