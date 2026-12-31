# Excalibur SIMULATE 无板卡验证

XP SP3 x86，VC6 12.00.8168，ExcCD 的 M4K1553MCH Software Tools/excMSVisual。原始输出 result-xp.log 使用 GBK，SDK 文件摘要见 sdk.sha256。未链接项目 mch_sim。

在隔离的 XP 测试机上，将 probe.cpp、build.bat、Proto_mch.h、Error_mch.h、error_devio.h、flags_mch.h 和摘要里的三个库文件放入同一可写目录，运行 build.bat >result.log 2>&1。run.bat 是可选的 A 盘中转脚本，测试时使用专用软盘镜像。各用例独立运行，程序仅屏蔽系统崩溃对话框，仍记录进程退出码。

- init 成功，句柄 0，命令字 0x0C2A，释放成功。
- bc 和 rt 均在首次 Set_Mode_MCH 调用时以 0xC0000005 退出。
- pair 得到两个句柄 0、1，首次设置 BC 时同样退出。后续数据块、调度、传输检查未执行。

结论仅适用于本次无板卡配置。未测试真实板卡或其他 SDK 版本。
