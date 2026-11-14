# B黑屏后的源码复核与最小建议

日期：2026-11-14。来源会话报告：B三文件烧录校验通过、esptool退出0；串口确认NATIVE-BAND2-B初始化返回、执行到Round 1: bars，用户目视黑屏。之后另读10秒无新输出；没有明确timeout/panic。来源已恢复A应用并等待目视结果。以上是来源回报，本排查任务没有打开串口、复位或烧录。

后续现场更新（来源已确认）：只恢复A应用仍黑；用户拔Type-C至少10秒后再接，观察后确认“现在亮了”。当前为A应用+B bootloader。由此不能把黑屏单独归因于B；B冷启动没有单独验证。README和manifest已更新为“来源曾反馈黑屏，B冷启动未知”，不再使用确定性归因。保留镜像与构建记录，不重复刷B。下文先前分析按当时证据保留，最小建议已据亮屏后的A基线准备C。

进一步更正（2026-11-14A视频）：稳定纯色页没有持续白线；此前用作B动机的“蓝底持续双白线”已撤回，切换帧的窄条是分带刷新的过渡残留。B的分带假设因此失去主要依据，B仅保留为历史对照。视频证据见 `documents/materials/2026-11-14-screen-A-video-review/video-review.md`。

## 1. GPIO0三条警告的精确路径

本机IDF v6.1文件：

- `components/esp_driver_spi/include/driver/spi_common.h:63`：QUAD=DUAL|WPHD=0xC0；:65 OCTAL=QUAD|IO4_IO7=0x1C0。
- `src/gpspi/spi_common.c:998`：初始化IO传入MASTER|bus_config.flags。
- :644–647 将data4/5/6/7全为0识别为blank，因此不标记io4_7_enabled；这部分兼容逻辑确实存在。
- 但GPIO matrix分支:787只判断 `if (flags & SPICOMMON_BUSFLAG_OCTAL)`，没有要求完整的OCTAL组合；QUAD=0xC0与OCTAL=0x1C0按位相与为非零，故仍进入扩展四脚循环。
- :788–798对每个非负data4..7调用s_spi_common_bus_via_gpio；由于四项都为0，依次给GPIO0路由spid4..spid7信号。
- :619–631执行gpio_matrix_input/output及gpio_func_sel；:613–615对已预留的GPIO发出conflict警告。四次配置同一GPIO，首次预留后再出现三次警告，数量与来源日志一致。

这不是“全零兼容逻辑完全没生效”，而是兼容检查与后续位掩码分支不一致造成的额外GPIO路由。显式写data4..7=-1可在:796跳过四次路由，避免GPIO0的副作用。

边界：A和B都使用相同bus配置；实际D0/1/2/3=11/10/9/8、CLK12、CS40没有被该循环改为GPIO0。颜色事务在esp_lcd_panel_io_spi.c:399–401仍设置SPI_TRANS_MODE_QIO，并未因这一条件自动变成8线颜色发送。因此确认配置缺陷不等于确认B黑屏根因；不得据此宣称只加-1就能修复显示。

## 2. 2行1640字节假设的遗漏与可证实范围

已重新比较A/B：实际sdkconfig和CO5300 SPI驱动相同，应用SHA仍与各自交付一致。

B参数：x=0..409，首带y=0..1，末带y=500..501，每带1640字节=13120bit；251带覆盖完整502行，宽度、起点、块高偶数，长度4字节对齐。

IDF spicommon_dma_desc_alloc将1640向上按4092取整，主机最大事务4092字节；esp_lcd_new_panel_io_spi:124–126读取实际最大长度。颜色1640字节不超过此值，因此该块不在esp_lcd层拆为多笔SPI事务。

spi_master.c:1108–1154检查buffer、主机最大长度、半双工/多线兼容、硬件最大长度等，没有“至少16行”或“不得1640字节”的限制。B数据来自片内MALLOC_CAP_DMA；低于4092且对齐仅能证明主机单描述符条件成立，不能证明AF-51面板一定接受或在这个命令节奏下正确更新。

A->B这一参数实际同时改变：

- 描述符链长度；
- 每次窗口高度；
- CASET/RASET/RAMWR重复次数（32→251）；
- 块间命令与回调/主任务调度时序；
- 单次缓冲与总线max_transfer分配。

因此之前将B称为“单描述符对照”仍成立，但如果把它理解成只隔离DMA描述符而完全不影响面板时序，就是遗漏。供应商PDF没有提供最小写窗口/块高、窗口命令间隔、AF-51写GRAM细则，旧通用手册的偶数条件不能当作对本面板完整写入协议的证明。黑屏结果要求撤回B的有效性，不能继续以“单描述符更稳”为依据推荐它。

## 3. 10秒无日志不等于卡住

A/B当前都仅在每轮开始打印Round。色条等待4秒，5张纯色各1.2秒，再框十字4秒，下一轮日志至少14秒加刷新耗时后才出现。因此Round1之后单独10秒无输出可以是正常运行；结合现有日志，无法判定卡在哪一块，也无法认定回调已丢失。

此外draw_bitmap内部会进入IDF的acquire_bus/get_trans_result/队列等portMAX_DELAY等待；应用的3秒信号量超时只在draw_bitmap返回后执行。没有timeout输出既不能证明draw已经返回，也不能证明它卡住。当前可确认的只是打印Round1时尚未进入首轮draw_pattern，之后缺少细分观测。

## 4. 最小建议（本轮先报告，未构建C）

先以来源恢复A后的目视结果确定可重复基线。若A恢复原显示：以A的16行写入作为下一版起点，只修正确认的未使用引脚配置，并加最少观测日志，避免继续使用B的两行块。

建议只改一个文件 `main/screen_main.c`，约15–25行：

1. bus显式增加 `.data4_io_num=-1, .data5_io_num=-1, .data6_io_num=-1, .data7_io_num=-1`（4个字段）；其余活跃GPIO与QSPI flags不变。
2. 每个图案开始/结束加标签；首块draw前、draw返回后、回调信号量完成后各加一条主任务日志，用于分辨提交阶段和DMA等待。避免在ISR内打印。
3. 保持A的410×502、BAND16、gap0、10MHz、RGB565交换、init、亮度、图案与停留时长；不同时增加偏移、FE命令、改时钟或换颜色格式。不修改IDF或CO5300驱动。

此补丁只承诺清除额外GPIO0配置并提高可观测性，不承诺修复底带/白线。若A恢复后仍全黑，则不将B的块高当成唯一因果，应先把这一事实与供电/复位状态分开记录。

## 5. 更正上一份交付说明的一个校验错误

先前README和回报曾写“A/B bootloader及partition table相同”。逐项重新计算证实：partition table相同，但bootloader不同。该比较表述错误已更正；各版本manifest中的实际SHA值一直各自正确。

- A bootloader：fc486cff329490c2ec7faf8a60cbd0a759c4ae68ac117112a2b5527e71ed4078。
- B bootloader：0138de7ddf91e48f0c5d759aa3ea1d865e6e38317a5793a5bd96dafd8a15bd30。
- 公共partition table：7f00b6c042a89b15b0cac534f82ed988caf29278ff5700b0c511eb1b5bb7c820。
- A app：a8fbf2430d42200313329425f910aea1a8813428fc29893d0d435158ee03cfac。
- B app：2ee8baac2430fa919299af348acbd1090a41c0644d61aedf037fae07056d7583。

来源只恢复A应用时，板上bootloader可能仍是B版本；B已能启动应用，现无证据认定bootloader差异导致屏幕黑屏，但不能再把整套三文件称为完全恢复A。没有因此建议或执行额外刷写。

本轮没有新固件构建，没有新的构建退出码；B原构建BUILD_RC=0仍只说明编译成功，不代表实物通过。
