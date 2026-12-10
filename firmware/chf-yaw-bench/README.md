# CHF 5 V 偏航台架变体

躯干用 Raspberry Pi Pico（RP2040，MicroPython）和 Pololu 2134 DRV8834 载板。头部沿用 ESP32 点头驱动。PC 本机 HTTP 适配器通过独立 3.3 V USB–TTL 控制躯干 Pico，通过原 WLAN 转发点头。原双板 J8/J9 USB/CC 网络、其他 API 和设备工具沿用原定义。试装时断开原偏航舵机输出和执行器。适配器仅监听 127.0.0.1。

## 接线及起测

| Pico | 对端 |
| --- | --- |
| GP0 TX / GP1 RX / GND | 独立 3.3 V USB–TTL 的 RX / TX / GND，115200 8N1，适配器电源脚悬空，Pico 另用 USB 供电 |
| GP2 / GP3 | STEP / DIR，各用 10 kΩ 下拉 |
| GP4 | 载板 EN，低有效，以 10 kΩ 上拉至 Pico 3V3 |
| GP5 | 零位干接点到 GND，以 10 kΩ 上拉至 Pico 3V3，零位闭合 |
| GP6 | 载板 FLT，使用载板与 SLP 间现有上拉 |
| GP7 | 载板 SLP，以 10 kΩ 下拉至 GND |
| GND / 3V3 | 共地，M0 接 GND，M1 接 3V3（1/8 微步），CFG 保持载板出厂 STEP/DIR |
| 电机 VMOT / GND | 台架受保护 5 V / GND，驱动端就近 47 µF 或更大电解电容 |
| 载板 A1/A2、B1/B2 | 厂图分别为棕/黑、白/红，先量实际两相与插头顺序 |

零位开关固定于躯干，临时窄凸片随中空输出轴。先核对干接点动作行程，中位闭合，离中心 3° 前释放。上电后只允许人工对中。

DRV8834 的 I_FS = VREF / (5 × Rsense)。将 #2134 的 R2、R3 统一换成 0.47 Ω 1%（先核对载板版号、焊盘与图纸），将 VREF 起设 0.235 V。原装 0.10 Ω 等效为 0.050 V。桥禁能时量 VREF，再以电流探头在低速微步峰值分别复核约 100 mA/相，确认峰值及热态再装头。驱动先用独立限流 5 V，确认压降和保险档余量后才考虑用 PCB2 的受保护 5V_MAIN。 [TI 数据手册](https://www.ti.com/lit/ds/symlink/drv8834.pdf) · [Pololu 2134 载板](https://www.pololu.com/product/2134) · [载板原理图](https://www.pololu.com/file/0J616/drv8834-low-voltage-stepper-motor-driver-schematic-diagram.pdf)

## 运行

1. 在 Pico 安装官方 MicroPython，把 main.py 放到板上 /main.py。PC 安装 pyserial 后运行 **python look_bridge.py COMx --head http://头部地址**。只测偏航可省略 --head。头部点头需要本次增加 pitch_only 的固件。
2. 禁能时手动离开标记再对中，确认零位闭合，再 POST http://127.0.0.1:8765/api/yaw/home。先脱开头部负载核实正负方向，必要时调整 DIR_POSITIVE。
3. POST /api/look，例如 {"pan":5}、{"pitch":2}。台架工作范围 pan ±60°、pitch ±22°。仅给 pitch 时跳过躯干串口，头部使用 pitch_only 路径。旧请求保持原舵机语义。
4. 接受 pan 只表示已收目标。每 250 ms GET /api/yaw/status，直到 READY 且步数到达目标。继续轮询可维持约 1.5 s 通信租期。超时、失联、驱动故障、零位异常时禁能，位置计数失效，须重新归零。POST /api/yaw/stop 可主动禁能。Pico 硬件看门狗及 EN/SLP 偏置覆盖控制器重置。
5. 混合请求先校验两角度，偏航拒绝时不发点头。若偏航先接受但头部转发失败，适配器尝试停止偏航并返回部分执行信息。开环计数无法证明未失步。

样件仍需检查臂端开关夹具、实际线束与驱动支路电源。
