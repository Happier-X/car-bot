# tzfix-20261122-01

- 日期：2026-11-22
- 内容：settimeofday 用真实 UTC + TZ=CST-8，修 next_fire/resolved_at 偏移 8 小时
- xiaozhi.bin SHA256：92e5ee663ebd36cc0ba59471cdca0d9ac4dd72afd09312f6ed22935a81b2e237
- app 2,686,512 B，ota_0 余 1,442,256 B
- 构建：CHILD_EXIT_CODE=0，BUILD_COMPLETE=True，stderr 0 B
- 烧录：五区全部 Hash of data verified
- 回归：见 VERIFICATION.md（时钟/MQTT/OTA/闹钟/epoch 比对）

