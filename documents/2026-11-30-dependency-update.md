# 依赖更新与影响评估（2026-11-30）

工作目录：`firmware/xiaozhi-esp32`。本次在上一轮（2026-11-28）补丁基础上完成了核验、补丁收敛和新增更新，未提交、未推送、未刷写硬件。

## 一、结论速览

- 依赖表已经解析到「当前声明的约束允许的最新版本」，锁文件由官方 `idf-component-manager`（本机新装，6.x）重新求解，结果与工作区锁文件逐字节一致（仅 `manifest_hash` 随清单改动变化）。
- 本轮新增三项更新：`esp_video` 分目标版本规则（跟随上游 P4 兼容修复）、C6 触摸条件嵌套修复、`sdkconfig.defaults` 允许覆盖 MQTT 任务栈（配合 esp-ml307 3.8.3）。
- 图片工具链已用真实素材跑通：Pillow 13.0.0 + lz4 4.4.5 转换 `documents/2026-11-14-实物接线图-总览.png` 成功。
- 仍有 14 项依赖落后于注册表最新版，其中大多数是上游刻意钉住的版本或需要同步改代码，见第四节。**没有盲升。**
- 未做固件编译：本机没有 ESP-IDF 安装（`C:/esp/v6.1/esp-idf` 不存在，`IDF_PATH` 为空）。所有“已验证”仅指依赖解析、清单结构、主机测试和 Python 工具链，不代表硬件可用。

## 二、实际改动

| 文件 | 改动 |
| --- | --- |
| `main/idf_component.yml` | esp_lcd_axs15231b `^2.1.0`→`^2.1.1~1`；78/esp-ml307 `~3.8.2`→`~3.8.3`；led_strip `~3.0.3`→`~3.1.1`；esp_lvgl_port `~2.9.0`→`~2.9.2`；esp_wifi_remote `^1.6.4`→`^1.6.5`；esp_video 增加 P4 `^2.6.0` 分支；CST3530 条件改为嵌套 OR |
| `dependencies.lock` | 由官方工具重新求解生成（esp32s3） |
| `sdkconfig.defaults` | 新增 `CONFIG_MQTT_USE_CUSTOM_CONFIG=y`、`CONFIG_MQTT_TASK_STACK_SIZE=4096` |
| `scripts/Image_Converter/requirements.txt` | lz4 `4.4.4`→`4.4.5`；Pillow `11.3.0`→`13.0.0` |
| `scripts/Image_Converter/README.md` | 注明 Python ≥3.11（Pillow 13 要求）与 pngquant 依赖 |

锁文件版本变化：

| 组件 | 原 | 新 |
| --- | --- | --- |
| 78/esp-ml307 | 3.8.2 | 3.8.3 |
| 78/esp-wifi-connect | 3.3.2 | 3.3.3 |
| espressif/esp32-camera | 2.1.9 | 2.2.0 |
| espressif/esp_lcd_axs15231b | 2.1.1 | 2.1.1~1 |
| espressif/esp_lvgl_port | 2.9.0 | 2.9.2 |
| espressif/freetype | 2.14.3~1 | 2.15.0 |
| espressif/led_strip | 3.0.3 | 3.1.1 |
| espressif/usb | 1.6.0 | 1.6.1 |
| espressif/esp_lcd_co5300 | 2.1.0 | 2.2.0 |
| espressif/esp_image_effects | 1.1.0 | 1.2.0 |
| espressif/button | 4.2.1 | 4.2.3 |
| espressif/esp_lcd_st7701 | 2.0.2~2 | 2.0.3 |
| tny-robotics/sh1106-esp-idf | 1.0.1 | 1.0.2 |
| waveshare/esp_lcd_touch_cst9217 | 1.0.3 | 1.0.4 |

以上多数是清单原有 `^`/`~` 已经允许、只是锁文件没刷新的版本，属于正常锁刷新。

## 三、验证记录

1. **锁文件求解**：`ComponentManager('.').prepare_dep_dirs(...)`，`IDF_TARGET=esp32s3`，74 个依赖全部解析并下载成功；结果与工作区 `dependencies.lock` 完全一致。
2. **P4 路径**：同样方式以 `esp32p4` 求解，83 个依赖解析成功，取到 `esp_ipa 2.5.0` + `esp_video 2.6.0`，与上游「P4 pre-v3 库需 esp_ipa 2.5.x」的约束相符，无冲突。
3. **主机测试**：`python -m unittest discover -s scripts/tests` → 147 项，2 失败 / 12 错误 / 25 跳过。失败项与错误项在**回退本次依赖改动后完全相同**（已用 `git stash` 对比 `test_board_menu_is_sorted_and_matches_cmake`、`test_default_flash_options_are_not_repeated`），因此不是依赖更新引入。错误项为环境缺失（无 `idf.py`、无主机 C++ 编译器、临时目录无 git 基线）。
4. **图片工具**：新建 venv 安装 `requirements.txt`，`LVGLImage.py --ofmt BIN --cf RGB565 --compress LZ4` 转换真实接线图 PNG 输出 231 KB bin，成功；`AUTO` 索引色仍需 pngquant（未安装）。
5. **未做**：`idf.py build`、烧写、串口与硬件行为验证。

两处与本次无关但会一直让测试红的既有问题：`main/boards/car-robot/config.json` 重复写了项目默认值 `CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y`（`test_default_flash_options_are_not_repeated`），以及板级菜单排序与 CMake 不一致（`test_board_menu_is_sorted_and_matches_cmake`）。属于硬件/板级配置范畴，本次未改。

## 四、有意未升级的依赖（及理由）

| 组件 | 当前 | 注册表最新 | 保持原因 |
| --- | --- | --- | --- |
| 78/esp-wifi-connect | 3.3.3 | 4.0.0 | 上游 `419363e6 feat: adopt esp-wifi-connect 4.0 advanced settings` 同步改了代码；只升依赖不移植会编译/运行失败 |
| espressif/esp-sr | 2.4.7（精确） | 2.6.2 | 上游钉死精确版本，唤醒词模型与 Kconfig 强绑定 |
| esp_audio_effects / esp_audio_codec | ~1.3.0 / ~2.5.0 | 1.4.5 / 2.6.2 | 新版本有 P4 rev≥3.0 的 CMake 门槛，产线还有 Rev1 板 |
| espressif/esp_mmap_assets | 1.4.0 | 2.0.1 | 主版本跃迁，资源分区/生成脚本需同步改 |
| lvgl/lvgl | 9.5.0 | 9.6.0 | 次版本含行为变化，上游仍锁 `~9.5.0`，需 UI 回归 |
| espressif/esp_hosted | 2.12.11 | 3.1.0 | 主版本跃迁，P4/H2 协处理器固件需一起换 |
| waveshare/esp_lcd_sh8601、esp_lcd_touch_cst9217 | 1.0.2 / 1.0.4 | 2.0.0 / 2.0.0 | 主版本；上游仍钉 1.x，非本机目标 |
| espressif/esp_lcd_st7796 | 1.4.0 | 1.5.0 | 上游 `~1.4.0` 有意限制 |
| esphome/esp-hub75 | 0.3.6 | 0.4.0 | 0.x 次版本视为不兼容 |
| bmi270_sensor / iot_usbh_rndis / adc_battery_estimation / touch_*_sensor | 0.1/0.2/0.3 系列 | 0.3/0.5/0.3 | 0.x 次版本可能破坏 API，且非 car-robot 使用 |

判断原则：以本项目上游 `78/xiaozhi-esp32` 的清单为基线（他们跑过 CI 全板构建），只接受「约束内自然刷新」与上游已配套改代码的项；跨主版本一律留给有构建环境时人工处理。

## 五、这轮更新带来的新能力与新影响

### 直接影响 car-robot（S3 + CO5300 + 单麦单放）

1. **MQTT 任务栈可配置（esp-ml307 3.8.3）**：旧版把 4096 字节写死在组件里；现在库尊重 `CONFIG_MQTT_TASK_STACK_SIZE`。已在 `sdkconfig.defaults` 里显式写回 4096 保持现状，后续要给 TLS/MQTT 加栈只需改这一行，不必改组件或打补丁。
2. **esp-ml307 3.8.x 的 HTTP 客户端硬化**：不再把畸形 chunk 当结束、正确按 `Content-Length` 发送定长上传、keep-alive 复用前比较真实主机、按大小写不敏感匹配 `Transfer-Encoding`、析构时先收接收任务。项目里 `esp32_camera.cc` 为绕开分块上传而手工设置 `Content-Length` 的注释与写法可以保留，但**“服务器拒绝 chunked 就必须自己算长度”不再是必须的变通**，其他上传路径可先试默认分块。
3. **CO5300 2.2.0**：新增低功耗支持、修复初始化与资源释放。当前 `car_robot_board.cc` 只调用 `esp_lcd_panel_disp_on_off(true)`，没有用面板睡眠；可以在熄屏/待机路径接低功耗接口，减少待机电流。
4. **esp_lvgl_port 2.9.2**：修复 LVGL 9.0–9.2 的 `RGB565_SWAPPED` 构建、PPA 旋转叠加 `swap_bytes` 的双重字节交换、S31 PPA 构建。对 car-robot 的意义是**旋转 + 字节交换的组合路径被官方修正**，可作为后续把 flush 里的软件转置换成硬件旋转的验证依据（仍需实屏确认 MADCTL 行为，见下）。
5. **usb 1.6.1**：修复外部 Hub 断开时的设备/HCD 通道泄漏、P4 断开时的断言、字符串描述符越界读，并新增通道 data toggle 复位 API。走 `usb_host_uvc` 的板子（P4/S3 摄像头）断连重连稳定性提升。
6. **button 4.2.3**：新增 `hys_ctrl_mode` 硬件迟滞配置（含 P4），可消除慢边沿误触；car-robot 无按键，暂无收益。

### 影响其他板子（共享依赖）

- **led_strip 3.1.0/3.1.1**：新增 `led_strip_refresh_async()` / `refresh_async_done()`（可延后等待，无双缓冲）、RMT 运行时切 GPIO、修正 WS2812/SK6812 时序到数据手册下限、显式包含 FreeRTOS 头修复 IDF 6.1 构建。使用方是 DF-K10、kevin C3 等板，car-robot 不用。
- **esp_video 2.6.0**（已随清单刷新进入）：新增 ISP 的 AWB 色温、AF 窗口与权重、AGC 测光权重/目标偏置运行期接口，以及 AE 串口扫描调试；UVC H.264 码率/GOP 运行期控制。MIPI 摄像头板可以把“点按对焦/测光”做成标准 V4L2 控制，而不是自己写 sensor 寄存器。
- **esp_image_effects 1.2.0**：给 P4/S31 加了 PIE 加速和按芯片修订选库；S3 无变化。
- **esp32-camera 2.2.0**：S31 支持与维护性修复，本项目摄像头走 esp_video/UVC 路径，影响有限。
- **freetype 2.15.0**：字体渲染库常规升级，需在用到矢量字体的板上确认字形与内存。

## 六、可以做的优化设计（建议，未实施）

1. **硬件旋转替代每帧软件转置**（收益最大）：`car_robot_board.cc` 现在每帧把 502×410 逐像素转置到 `transpose_buf_`，还额外占一块 DMA 缓冲。CO5300 驱动自 2.1.0 起支持通过 `esp_lcd_panel_swap_xy()`/`mirror()` 旋转，2.9.2 又修了 PPA 旋转叠加字节交换的问题。建议在实屏上验证 swap_xy + gap 组合，成功即可删掉转置循环与临时缓冲，省 CPU 与 PSRAM。
2. **面板低功耗接入**：用 CO5300 2.2.0 的低功耗接口实现“熄屏但不断电”，配合现有 `AUDIO_CODEC_PA_PIN` 关断做整机低功耗档。
3. **MQTT/TLS 栈按链路分档**：`CONFIG_MQTT_TASK_STACK_SIZE` 现在可调，可为 4G(TLS) 与 WiFi 分别设栈，避免统一按最大需求配置浪费 RAM。
4. **上传路径去特例**：借 esp-ml307 3.8.x 的定长写/分块修复，逐一复核 `esp_video.cc`、`sscma_camera.cc`、`esp32_camera.cc` 里为“服务器不吃 chunked”写的自定义长度计算，能删的删，减少自维护代码。
5. **摄像头板标准化 3A 控制**：把 esp_video 2.6 的 AF/AWB/AGC 窗口接口接成 MCP 工具或 UI 手势（点按对焦），替代板级私有寄存器写法。
6. **依赖审计脚本化**：把本次流程固化成 `scripts/check_deps.py`（对比注册表最新版、标注被约束卡住的原因、调用 Component Manager 重解），让定时任务几秒出报告，而不是每次重新摸索。
7. **修掉两处既有测试红灯**：删除 `car-robot/config.json` 中重复的 flash size 行；按 `main/CMakeLists.txt` 重新排序 `Kconfig.projbuild` 的板级菜单。

## 七、风险与待办

- 未编译、未上板：锁文件与清单在解析层自洽，但 API 兼容性（尤其 esp32-camera 2.2.0、freetype 2.15.0、esp_video 2.6.0）必须经 S3 目标构建确认。
- 需要按 `firmware/xiaozhi-esp32/AGENTS.md` 恢复 ESP-IDF `release/v6.1`（最低 6.0.1）后执行：`python scripts/build.py car-robot --name car-robot`，并对涉及显示/音频的路径做冒烟。
- 是否把 `78/esp-wifi-connect` 升到 4.0.0 并移植上游 `419363e6` 的代码，需 owner 决定；4.0 带“高级 WiFi 设置”能力，但改动面在联网初始化。
- 升级窗口建议与硬件/测试同学约定：先构建、再刷机、再跑 `documents/` 里的语音与屏幕验证清单。
