# 语音准备验证记录

日期：2026-11-17。详细链路与上板步骤见 `VOICE_BRINGUP.md`。

## 验证边界

- 源码检查完成；本任务没有读取设备凭据、打开串口、复位、烧录或启动板上 WiFi。
- `CAR_ROBOT_ENABLE_WIFI` 仍为 0；任何构建成功只证明离线开关配置可构建，不证明联网条件分支已编译或实测。
- 保留原有未提交修改；本任务只修改 `application.cc` 中车载输入监测启动位置和 `no_audio_codec.cc` 的双麦尾块计算，另新增本目录两份语音说明。
- 触摸任务明确交接共享 build 后串行运行现有 `workspace/tmp/build_xiaozhi.ps1`，真实子进程回执 `CHILD_EXIT_CODE=0`；stderr 为空，stdout 包含 `Project build complete`。
- 本次为增量构建；本轮日志未重新编译 C++，补丁所在 application.cc / no_audio_codec.cc 的对象时间均晚于源码（已由共享构建更新），本轮完成依赖检查和产物大小检查。构建前后对 application、codec、板级、config、face 两文件的 SHA-256 对比无变化。
- 首次后台启动因误设 1 秒超时被停止，未取得子进程成功回执；确认没有残留 IDF/ninja/cmake 进程后，以 10 分钟上限重新运行成功。没有把首次中断计作通过。

## 离线构建产物

冻结目录：`C:/esp/voice-prep-20261117-01`，独立于共享 build 和触摸实测镜像。

| 文件 | 字节数 | SHA-256 |
|---|---:|---|
| xiaozhi.bin | 2,626,496 | e5277288011a036241ddade759e95c03e5ecc334cb93cfd36e518e646db25e6f |
| generated_assets.bin | 1,578,891 | 070aa0e50b2cf822e91129e3060d87b6946076fb9f5a15572c6ec2b6a4fb0aa0 |

目录还保留 bootloader、分区表、构建 stdout/stderr、真实子进程回执、主机测试日志和 `manifest.json`。应用分区 0x3f0000，主程序 0x2813c0，余量 0x16ec40（36%）。这些文件没有烧录到板上。

此构建仅针对当前 ESP32-S3 车载板、WiFi=0；没有构建其它代表性板型、联网开关分支或分别验证两种传输，后续必须补测，不能把通用代码存在视为通过证据。

## 主机测试

命令：

```text
C:/Espressif/tools/python/v6.1/venv/Scripts/python.exe -m unittest discover -s C:/esp/xiaozhi-esp32/scripts/tests -v
```

实际退出码：1。

```text
Ran 147 tests in 129.895s
FAILED (failures=2, errors=6, skipped=28)
```

两项断言失败：

- `test_board_menu_is_sorted_and_matches_cmake`：已有 Car Robot 菜单位置不符合自然排序。
- `test_default_flash_options_are_not_repeated`：已有 car-robot/config.json 重复指定默认 16MB Flash。

六项错误：

- `test_configured_build_options_are_verified`
- `test_disabled_build_options_accept_symbols_hidden_by_kconfig`
- `test_configure_build_replaces_stale_sdkconfig_backup`
- `test_configure_build_uses_all_cmake_values_in_one_run`
- `test_zip_is_always_recreated`

上述五项在 Windows 清理临时目录时遇到 WinError 32/5。

- `test_zero_length_lace_is_processed_without_more_input`：WinError 2，缺少测试需要的可执行工具。

28 项跳过以测试报告为准，主要涉及主机 C/C++ 编译器不可用。未对这些已有配置或测试环境问题作范围外修复。本次没有建立干净基线对照运行，不能把测试失败概括为本次音频补丁导致。

完整日志：
`C:/Users/zhf52/AppData/Roaming/Cindy/owners/529faf09f9ef01d1733d/bots/bot_1794136263707_mctuz9/workspace/tmp/voice-host-tests-20261117.log`

## 资源与配置证据

- 当前 sdkconfig：ESP32-S3、16MB Flash、Octal PSRAM、240MHz；欠压检测保持启用。
- 热点配网已选；AFE 唤醒与语音处理已选；服务端 AEC 未选，codec 无回声参考。
- `build/generated_assets.bin` 检查时大小 1,578,891 字节，检出 `wn9_nihaoxiaozhi_tts` 名称。此项不能证明板上已经烧录同一份资源或模型已初始化。
- 已对本次 C++ 增量所在行运行仓库配置的 clang-format；`git diff --check` 通过。已有其它修改不作全文件格式化。

## 仍需实测

供电与 PHY 初始化稳定性、联网分支编译、热点配网、激活/绑定、真实协议和音频通道建立、识别及播放、唤醒、按钮打断延迟、唤醒词打断及误唤醒、短块定位阈值、断网恢复，以及触摸/驾驶反馈/脸/口型共同运行。均不得用“已有框架”或一次离线构建替代通过结论。
