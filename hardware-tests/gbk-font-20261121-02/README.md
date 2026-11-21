# GBK 全量本地字库验证（2026-11-21）

## 结论

**通过（显示基础中文）**。GBK 全量 21,791 个码位已生成并打进 assets，设备冷启动后从 assets 加载 `font_noto_sans_gbk_20_4.bin`，屏幕中文显示正常，全程无 Brownout、ESP_ERROR 或 Backtrace。

本轮用户明确结束测试，因此**生僻字/长句上屏未单独实测**，只确认了启动提示等基础中文显示正常；这一项如实标为未测，不冒充已通过。

## 构建

- `Project build complete`
- 真实子进程 `CHILD_EXIT_CODE=0`
- 最终增量构建 `stderr`：`0 B`、`0` 行
- 首次完整配置构建 `stderr`：`22,185 B`、`156` 行；其中 `76` 行 esp-sr Kconfig `NOTE`、`5` 行 ESP-IDF CMake 警告，`error/fatal/failed` 匹配数为 `0`
- 构建脚本：`tmp/build_gbk_font_20261121b.ps1`
- 完整配置日志：`logs/full-configure-stdout.log`、`logs/full-configure-stderr.log`
- 最终增量日志：`logs/build-stdout.log`、`logs/build-stderr.log`

## 字库

- 字符集：GBK 全量 **21,791** 个码位；其中汉字 **20,902**、非汉字符号 **889**
- 额外加入 ASCII、Latin-1、Latin Extended-A 与常用标点/符号块；按方案 A，源字体没有的 **1,366** 个额外码位未包含
- 生成本身：**22,398** 个源字体可用码位；cbin cmap 实含 **22,411** 个码位
- 覆盖核对：GBK **21,791 / 21,791**，缺字 **0**
- 格式：20px、4bpp、`--no-compress`、`--no-prefilter`
- cbin：**4,502,228 B**
- assets：**4,793,655 B / 8,388,608 B**，剩余 **3,594,953 B**
- app：**2,629,184 B / 4,128,768 B**，剩余 **1,499,584 B**
- assets `index.json`：`text_font=font_noto_sans_gbk_20_4.bin`，`text_font_meta={charset: gbk, size: 20, bpp: 4, bundle: gbk-local}`
- 字体完全本地加载，`glyph push` 已关闭，不走服务端补字

## 烧录

- 镜像：`hardware-tests/gbk-font-20261121-02/`
- 偏移：`0x0 / 0x8000 / 0xd000 / 0x20000 / 0x800000`
- 烧录进程退出码：`0`
- 五个区域全部出现 `Hash of data verified`（共 **5** 次）
- 未做全片擦除；未改 NVS/eFuse
- 烧录日志：`logs/flash-20261121-01.log`
- 烧录后未自动复位，由用户整机断电并重新上电

| 区域 | 偏移 | 字节 | SHA256 |
|---|---:|---:|---|
| images/bootloader.bin | `0x0` | 16,736 | `0f53805b2fee489077e6c3c04c60732328c67f1036f817f5c6e17e6dbd928dda` |
| images/partition-table.bin | `0x8000` | 3,072 | `4811619cacae08ef2e0e71b7220c6033a346ca5da7ca179082408c963ef530b5` |
| images/ota_data_initial.bin | `0xd000` | 8,192 | `7d2c7ac4888bfd75cd5f56e8d61f69595121183afc81556c876732fd3782c62f` |
| images/xiaozhi.bin | `0x20000` | 2,629,184 | `69df330604feb375850f94d801f4dc980b4588a2a10695735abb9463d3a537bc` |
| images/generated_assets.bin | `0x800000` | 4,793,655 | `7347648d36a26f379ca143037f6ff84a9104d68dec289db2ff4d6d9bfdafced9` |

## 冷启动与显示

- 串口日志：`logs/serial-boot-20261121-01.log`
- 冷启动首段包含 `rst:0x1 (POWERON)`；用户整机断电重上电后串口经历 `port lost` → `port open`，再次进入启动流程
- 启动日志出现：
  - `Assets: Loaded local text font font_noto_sans_gbk_20_4.bin (glyph push disabled)`
  - `LcdDisplay: Turning display on`
  - `Application: Activation done`
  - `WifiStation: Got IP: 192.168.1.121`
- 串口错误扫描：`Brownout=0`、`ESP_ERROR/Backtrace/panic=0`
- 用户确认屏幕显示正常，启动中文提示完整，无方块/乱码
- 音量保持 80；`config.h` 仍为 `CAR_ROBOT_ENABLE_WIFI 1`

## 未测边界

- 生僻字/长句上屏：未测（用户明确结束本轮）
- 多次上下电重复性：只做了本轮冷启动，未做多次重复
- NFD 组合附加符号：未完整支持；SourceHanSansSC 仅含少量组合符号，GBK 本身不受影响
- 未验证节日特效等后续功能，字库已为其提供本地中文基础

## 产物校验

- manifest SHA256：`30ad8fc865e5b15bee113e355fcf27c82f97c6c09049197216626f90b05fb5a9`
- 固件提交：`1eb7d3a6dd336c2e332457398855071f17f6b80d`
- 源码补丁：`source/firmware-working-tree.patch`，SHA256 `b309e3da5df2fdbe7dac4d14878a04092c0c407a6c3305305f5c07d1e23609de`
- 生成脚本：`source/build_gbk_font.py`
- 字库源文件：`source/font_noto_sans_gbk_20_4.bin`
