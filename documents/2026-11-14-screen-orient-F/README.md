# ORIENT-F · 横屏方向修正 + 一眼可辨角标

**2026-11-14 上板验证通过（来源会话烧录，用户目视确认）：** 黄三角与红方块位于画面左上角，白框四条边完整、十字连续、无绿边。拍摄时转接板在右侧、面板平放，`ORIENT=1` 在该摆放方向下正确。

屏幕测试阶段到此收尾，不再开新的几何变量，也不再安排新的烧录任务。

**方向值取决于装配，不是面板固有属性。** 当前 `ORIENT=1` 只对应“转接板在右、面板平放”这一姿态；换装配方向就会变成另一个值。正式固件不应靠人工改宏，而应在装配完成后由 IMU 做一次性标定确定朝向，之后自动套用对应映射。标定未实现前，任何新姿态都需要重新目视确认。

E 上屏后横屏转置本身正常（竖向等宽色条、无绿边、无撕裂），但整体方向差 180°。F 只改方向开关并加一个明确的角标，其余全部沿用已验证的硬件配置。

## 为什么是180°而不是x镜像

色条左右颠倒时，180° 旋转和 x 镜像都会得到同样结果，所以色条不能用来判别。判别依据是角标：

- 代码中角标位于逻辑左上 (12..52, 12..52)。
- 纯 x 镜像 → 角标应到右上，仍在水平中线以上。
- 180° 旋转 → 角标应到右下，即水平中线以下。

E 的框页实测：红色区域中心落在显示区右侧且位于水平白线下方，即右下象限。因此是 180° 旋转。详细测量见 `orientation-evidence.md`。

映射关系也支持这一点：`ORIENT 1` 相对 `ORIENT 0` 正好是 `lx→LW-1-lx`、`ly→LH-1-ly`，即多转 180°。

## 改动（相对E）

1. `ORIENT 0 → 1`；`MIRROR_LOGICAL_X` 保持 0。
2. 框页新增 140×140 黄色直角三角形，直角顶点在逻辑 (0,0)；原有红色小方块保留在该三角形内部。
3. 启动日志标识改为 `ORIENT-F`。

未改：gap=22,0、BAND16、10MHz、RGB565 字节顺序、初始化数组与延时、亮度、四个未用数据脚、图案内容和停留时长、全部活动引脚、CO5300 驱动与 sdkconfig。`source-change-vs-E.diff` 是全部改动。

## 构建与产物

- ESP-IDF v6.1，真实子进程ExitCode=0，脚本BUILD_RC=0。
- 应用大小：240112字节；SHA256：`f3b483d641149fad102c3eca750a23ce65cd33bea27381e27dd9c1daddd7b06d`。
- 镜像头/校验见image-info.log；D/E/F 实际哈希比较见manifest.json的comparison。

|偏移|包内文件|字节数|实际SHA256|
|---|---|---:|---|
|0x0|firmware\bootloader.bin|22560|`0cf77aa0e51f84e677d4f3b52db04efe299a85983f720af5589f50fd33dfe1f5`|
|0x8000|firmware\partition-table.bin|3072|`7f00b6c042a89b15b0cac534f82ed988caf29278ff5700b0c511eb1b5bb7c820`|
|0x10000|firmware\screen-test.bin|240112|`f3b483d641149fad102c3eca750a23ce65cd33bea27381e27dd9c1daddd7b06d`|

## 来源会话执行时（本任务未运行）

现场 bootloader 已能启动 E，通常只需写应用：

```powershell
& 'C:\Espressif\tools\python\v6.1\venv\Scripts\python.exe' -I -m esptool --chip esp32s3 --port COM6 --baud 115200 --before default-reset --after hard-reset write-flash 0x10000 'C:\esp\screen-test-native-orient-F\build\screen-test.bin'
$flashRc = $LASTEXITCODE
Write-Output "FLASH_RC=$flashRc"
```

## 判定

- 日志应为 `ORIENT-F`，orient=1 mirror=0。
- 框页：黄色直角三角形应位于视野**左上角**，红方块在其内部；十字与边框连续。
- 色条页：从左到右应为红、绿、蓝、白、黑、黄、青、品红。
- 若黄三角落在右下：方向未纠正，先保留照片再判断，不要叠加其它参数。
- 若黄三角落在右上或左下：属镜像问题，改 `MIRROR_LOGICAL_X`，不要同时改 ORIENT。
- 绿边应继续不存在；切换瞬间窄条不算失败。

## 未验证部分

- 本屏仍缺供应商初始化与窗口原始资料。
- 长时间稳定性、亮度、CST9217 触摸、热表现均未测。
