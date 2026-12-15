# PCB2 头部控制

当前单轴无刷方案见 [direct3205](direct3205/README.md)。本目录顶层 main.c 仅供历史步进底板，不能用于单轴 PCB2_1。共用 neck_link.h 保持历史帧格式。

## 双 CHF 历史固件

PCB2 的 MSPM0G3507 通过两颗 DRV8834 控制 CHF-GW12T-15BY。右侧 42∶1 驱动偏航，左侧 118∶1 经双拉索驱动俯仰。PCB1 的双步进版通过 GPIO17 TX、GPIO18 RX 与 PCB2 的 PA11 RX、PA10 TX 通信。串口为 115200 8N1，目标和位置单位均为输出侧角度，帧定义见 [neck_link.h](neck_link.h)。

## 构建

- PCB1 使用 Git 84425c4 中的 car-robot-chf-stepper 构建配置。
- PCB2 在 CCS 导入 MSPM0 SDK 的 `LP_MSPM0G3507 / No RTOS / DriverLib / empty` 示例。用 [main.c](main.c) 替换示例的 `empty.c`，把 `neck_link.h` 放在同一源目录。使用示例自带的设备启动文件、链接配置和 DriverLib。应用直接初始化 PCB2 的 GPIO、UART0 和 SysTick，并使用复位后的 32 MHz 时钟。

## 双板联调

1. 首次镜像的两轴标定值为零，PCB2 只回传状态，电机电源保持关闭。先验证双向串口、两路 HOME、nFAULT、电机装配位和相电流限制。细分配置按 PCB2 首版全步模式。
2. 实测输出侧正方向和每度需要的步数。在各轴的 `steps_per_degree_milli` 填入带方向的每度步数乘以 1000，按样件较小一侧的可用行程设置 `limit_deg`。协议上限为偏航 ±60°、俯仰 ±18°。俯仰传动在整个授权行程内均须核对角度和止挡。
3. 将头部手动置于标定中位，确认两路低有效 HOME 连续有效。通过 `POST /api/look` 发出 `{"pan":0,"pitch":0}` 以启用驱动，再分轴发送小角度目标。回报的位置来自步数累计。开环控制无法测出失步和回差。
4. 验证断开 UART 和拉低任一 nFAULT。连续 200 ms 未收到有效命令或任一驱动报故障时关闭驱动和电机电源，故障锁存至 PCB2 复位。复位后重新确认两路 HOME 再启用。

UART 状态字的位 0 表示已启用，位 1 表示故障锁存，位 2 表示需要对准 HOME，位 3 表示未标定，位 4 表示等待零角度命令。
