# alarm-api-20261122-02

- 日期：2026-11-22
- 内容：/api/alarm/{set,list,cancel,stop} 薄包装（复用 AlarmManager）
- xiaozhi.bin SHA256：b5571e437d18fee520afdcb7b03cb2898126de7294ab0e0080741e0df6a20659
- app 2,663,424 B，ota_0 余 1,465,344 B
- 构建：CHILD_EXIT_CODE=0，BUILD_COMPLETE=True，stderr 0 B
- 烧录：五区全部 Hash of data verified
- 修复：httpd max_uri_handlers 12 -> 20（新增 4 个端点后通配 404/OPTIONS 注册失败）
- 实测：见 VERIFICATION.md

