# 原生尺寸候选 A · 尚未烧录

构建与镜像检查通过，不代表实物显示已正常。

- 工程：`C:\esp\screen-test-native-410x502`。
- 构建：ESP-IDF v6.1，真实 `BUILD_RC=0`；1087/1087 完成链接、二进制生成及分区检查。
- 应用：239408字节（0x3A730），1MB应用分区剩余77%。
- esptool image-info：ESP32-S3、DIO、16MB、80MHz；checksum和validation hash均valid。
- 应用文件SHA256：`a8fbf2430d42200313329425f910aea1a8813428fc29893d0d435158ee03cfac`。
- 只改几何：410×502、swap=false；增加候选日志标识。gap=0,0，其余显示参数和GPIO不变。
- 原工程及原交付包未改；未打开COM6、未复位、未烧录。

`diagnosis.md` 是完整证据、限制与下一步验收；`source-change.diff` 是源码差异；`manifest.json` 是每个烧录文件的偏移、大小和SHA256。`source/` 包含候选源码及实际sdkconfig。

首次构建被旧PowerShell将Kconfig提示写入stderr当成终止异常中断；改用Start-Process分别捕获stdout/stderr并读取子进程ExitCode后，本次完成构建。Kconfig关于bt/fatfs的bool默认值提示未阻止构建。不要将首次中断描述为C源码编译失败，也不要忽略它。

## 来源会话决定执行时使用的命令（本任务没有运行）

下面命令会实际打开COM6、复位并写入三文件。仅由来源会话统一安排；无需erase-flash，不涉及eFuse。

在PowerShell中运行以下整段，使用这次已构建的精确文件路径：

```powershell
& 'C:\Espressif\tools\python\v6.1\venv\Scripts\python.exe' -I -m esptool --chip esp32s3 --port COM6 --baud 115200 --before default-reset --after hard-reset write-flash --flash-mode dio --flash-size 16MB --flash-freq 80m 0x0 'C:\esp\screen-test-native-410x502\build\bootloader\bootloader.bin' 0x8000 'C:\esp\screen-test-native-410x502\build\partition_table\partition-table.bin' 0x10000 'C:\esp\screen-test-native-410x502\build\screen-test.bin'
$flashRc = $LASTEXITCODE
Write-Output "FLASH_RC=$flashRc"
```

本交付内的三文件副本位于 `firmware/bootloader.bin`、`firmware/partition-table.bin`、`firmware/screen-test.bin`；对应偏移依次是0x0、0x8000、0x10000。原工程build目录的文件与交付副本逐一核对SHA256相同。

## 上屏只看三件事

1. 看完整约14秒循环；横放的面板显示原生竖向坐标，图案相对旧版转90度属预期。
2. 固定青绿色L边是否消失；五张纯色是否覆盖全部可视区域，尤其黑页是否全黑；规律虚线是否仍在。
3. 白框十字和原生左上红块是否完整（物理圆角之外不计）。

若只剩单侧窄边，下一步才单独验证供应商偏移。若仍有条纹，下一步才单独降低QSPI时钟或更换经过本屏供应商确认的初始化；不要同时改多项。
