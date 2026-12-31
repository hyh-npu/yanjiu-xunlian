# VC6 / Windows XP 验证记录

日期: 2026-12-16
环境:
- QEMU 11.1.4 + KVM, x86 (qemu32), 1 GB RAM, 10 GiB qcow2
- Windows XP Professional SP3 (zh-hans, VL ISO x14-74070)
- Visual C++ 6.0 完整绿色版 (从用户提供的 vc6.0_cn_full 安装)
- 安装路径: C:\Program Files\Microsoft Visual Studio\VC98

## 已通过

编译/链接:
- `build_vc6.bat` 成功，输出 `build\lib\mil1553_core.lib` 和 6 个节点 exe；重启 XP 后再次执行也成功（脚本会自动设置 VC6 环境）。
- `build_vc6_tests.bat` 成功，输出 `mil1553_tests.exe` 和 `mch_api_tests.exe`。
- `scripts/build_mfc_smoke.bat` 成功，生成并运行最小 MFC 窗口 `build\bin\mfc_smoke.exe`。
- `scripts/build_vc6_vendor.bat` 成功：排除 `mch_sim`，用厂商 `Proto_mch.h` /
  `mchms.lib` 编译链接出 `adc_vendor.exe`、`ins_vendor.exe`、`mc_vendor.exe`、
  `bc_vendor.exe`。这一步只验证 API 编译/链接，未接板卡运行。

运行测试:
- `mil1553_tests`: "all mil1553 core tests passed"
- `mch_api_tests`: "all MCH API tests passed"
- 五进程 TCP smoke: 通过；BC seq 10..50，MFD seq 0.. 递增，ADC/INS/MC 数据随时间变化。
- 五进程 COM smoke: 通过；QEMU 虚拟串口 COM1(BC) <-> COM2(MFD)，经主机 PTY 中继；
  BC 输出 "connected to MFD serial (com) COM1"，seq 10..60；MFD 收到连续帧。
- MFC 最小窗口: 启动成功，标题 "VC6 MFC Smoke - Windows XP"。
- Linux 回归: legacy/vc6 3/3 通过；现代树 4/4 通过。
- 遗留非阻断编译警告: C4099（SocketHandle class/struct 前向声明不一致）、C4309（mch_sim.cpp:314 常量截断）、C4715（sim_bus.cpp:442 并非所有路径有返回值）；不影响本次测试。

## 尚未验证

- 真实 EXC-1553PCI/MCH 板卡与真实 1553 总线（当前只用 `mch_sim` / `sim_bus`）。
- 厂商 `mchms.lib` 在板卡上的运行；仅完成编译/链接检查。
- 五个课程 MFC 窗口（当前只做了 MFC 工具链 smoke 窗口）。
- com0com 安装；COM 路径用 QEMU 的 COM1/COM2 虚拟 UART 验证，覆盖了
  `Win32SerialPort` 的 CreateFile/SetCommState/ReadFile/WriteFile 路径。
- 真实 RS232 电气层、线缆、波特率精度和五台机器的物理部署。

## 文件

- 编译/单测日志: `vc6-logs/`（含全新启动后重建日志 `build-fresh-boot.log`）
- COM 日志: `vc6-logs/com_bc.log`, `vc6-logs/com_mfd.log`
- MFC/厂商构建日志: `vc6-logs/mfc_build.log`, `vc6-logs/vendor_build.log`
- 截图: `screenshots/winxp-com-bc.png`, `screenshots/winxp-com-mfd.png`, `screenshots/winxp-mfcwin.png`, `screenshots/winxp-vendorbuild2.png`, `screenshots/winxp-freshlog.png`
- VM 镜像: `../../../vm/winxp.qcow2`（仓库外）
