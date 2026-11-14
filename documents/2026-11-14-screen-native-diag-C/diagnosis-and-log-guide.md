# C：A基线的未用引脚修正与日志定位

日期：2026-11-14。本轮没有打开串口、复位、烧录、改线、eFuse或擦除操作。

构建过程说明：首次完整构建触及工具10分钟后台时限，被工具停止；当时没有C源码编译错误证据。确认没有遗留构建进程后，以同一源码和中间文件继续增量构建，后台时限改为30分钟。最终构建结果须以随后真实进程退出码为准，不能把首次限时停止当作C编译报错，也不能把中间产物当作已通过构建。

## 最新现场事实

来源会话报告：B曾经烧录校验成功、应用启动到Round1，但屏幕黑；只恢复A应用仍黑；用户完整拔掉Type-C至少10秒再上电后确认“现在亮了”。当前现场是A应用+B bootloader，不能称整套A。B本身的冷启动效果未知，不能认定B固件单独导致黑屏，也不再建议无证据重复刷B。

旧B包的README、manifest和黑屏复核报告已同步补上这项现场更新，保留历史构建和故障回报。

## C改了什么

独立工程：`C:\esp\screen-test-native-diag-C`，直接从保留的A复制，没有从B的两行配置继续改。

仅改main/screen_main.c，diff有12行新增（包含替换的注释/日志，净增8行）：

- 显式data4/5/6/7=-1，避免IDF路由未用信号到GPIO0。
- 每个图案打印PATTERN begin及PATTERN drawn，带kind与原始RGB565颜色。
- 每个图案首块y=0打印FIRST-BAND submit、draw returned、completion received。
- 启动标识改为NATIVE-DIAG-C。

没有改A的WIDTH410/HEIGHT502/BAND16、gap0,0、swap/mirror=false、10MHz、RGB565交换、亮度0x33、init命令/延时、实际D0..3/CS/CLK/RST映射、单缓冲等待回调、触摸关闭、图案像素或停留时长。不改IDF或CO5300驱动。

日志位于主任务，不在ISR内打印，也不为日志另加delay。日志本身会带来少量运行耗时，不能假设对逐微秒时序完全无影响。

## 修正的证据与承诺范围

IDF v6.1 spi_common.h中QUAD=0xC0、OCTAL=0x1C0。spi_common.c:644识别四个0为未配置，但GPIO matrix分支:787使用if(flags & OCTAL)，QUAD也进入；:788–798按非负pin路由，四个0产生一次预留加三次GPIO0冲突警告。四个-1使该循环全部跳过，不再由这条路径新增GPIO0路由。

A/B同样带有此缺陷，活动显示脚没有在该循环内重映射。因此C只修正额外路由并提供证据日志，不承诺解决绿条、白线或所有黑屏。日志/命令成功只证明主机侧处理，不能当作面板已确认接收。

## 日志读法

一次预期序列示例：

```text
NATIVE-DIAG-C: 410x502 BAND=16 ... IO4..7=-1 ...
Round 1: bars
PATTERN begin kind=bars rgb565=0x0000
FIRST-BAND submit y=0..15 bytes=13120
FIRST-BAND draw returned; waiting completion
FIRST-BAND completion received
PATTERN drawn kind=bars rgb565=0x0000; hold follows
```

其后等待4秒，再按以下solid顺序绘制，每张图案画完后等待1.2秒；最后kind=frame画完后等待4秒，再Round2。

|kind|rgb565|预期图案|
|---|---|---|
|bars|0000（该值不用于决定条带颜色）|红绿蓝白黑黄青品红八条|
|solid|F800|红|
|solid|07E0|绿|
|solid|001F|蓝|
|solid|FFFF|白|
|solid|0000|黑|
|frame|0000|黑底白框十字+原生左上红块|

PATTERN drawn表示所有带的主机传输/回调等待都完成，随后才开始原定停留；它不表示停留结束或屏幕显示正确。

- 只有submit，缺draw returned：定位到draw调用内部尚未返回，不能直接指定是哪个IDF内部等待。
- 有draw returned，缺completion received，之后明确DMA completion timeout：定位到主任务未收到首块信号量，保留完整错误日志。
- 有completion received但缺PATTERN drawn：首块通过，后续带未走完，仍不足以定位具体后续带。
- 所有PATTERN drawn持续出现、屏幕仍黑/异常：证明主任务和主机传输继续推进，应把面板状态/初始化/窗口与现场冷启动条件分开调查。

A/B只有Round日志，至少约14秒才下一条；C的阶段日志用来避免把正常10秒静默误判卡死。

## 下一轮来源会话验收

不依赖用户先提供视频才能编译C。来源会话统一决定刷写和串口观测时机，记录本次是自动复位还是完整断电启动；不把用户已报告的一次冷启动亮屏推广到所有固件。

如果选择C验证：

1. 确认应用启动标识NATIVE-DIAG-C，而不是A/B。
2. 看由扩展数据脚引起的三条GPIO0冲突警告是否消失；若仍出现，核对实际应用和完整日志，不能说这一修正已验证通过。
3. 对照每个图案begin/drawn和首块三个阶段日志，至少覆盖完整循环及下一轮开始。
4. 另行观察绿条、纯蓝页白线与框十字完整性。显示无改善仍是有效诊断结果，不宣布修复，不叠加offset/init/clock。

已确认当前分区布局与A/B一致、bootloader能启动A时，可由来源仅写C应用0x10000，避免本轮把bootloader也换成新构建；这不是本任务执行过的动作。若来源选择写完整三文件，则分别按C的manifest核对，不宣称A/B/C bootloader相同。C仍会附带完整三文件供留档。
