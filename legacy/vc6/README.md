# VC++ 6.0 / Windows XP 兼容版

本目录是路线 A 的 C++98 兼容实现，交付环境为 Windows XP + VC++ 6.0。五个通信节点独立运行，另有 sim_bus 和五个使用共享快照的 MFC 显示进程。参见 [组员启动说明](kit/README_zh.txt)。

## 1. 当前实现范围

- C++98 版本：`words`、`data`、`serial_frame`、`tcp`、`serial_port`、`sim_bus`、`mch_sim`、`app_support`；
- 五个控制台节点：`adc_node`、`ins_node`、`mc_node`、`bc_node`、`mfd_node`；
- BC/MFD 支持串口模式切换：
  - `--serial-mode tcp`：仿真 TCP 串口；
  - `--serial-mode com --com-port COMx [--baud ...]`：真实 Win32 COM API；
- `Win32SerialPort`：`CreateFileA`/`SetCommState`/`ReadFile`/`WriteFile`/`CloseHandle`，8-N-1、无流控；
- 新兼容层：C++98 类型、`SharedPtr`、`Mutex`/`Event`/`AtomicBool`、Win32 线程、Win32 超时串口、QPC/`gettimeofday` 时钟；
- 构建脚本：`build_vc6.bat`、`build_vc6_tests.bat`、`scripts/build_mfc_smoke.bat`、`scripts/build_vc6_vendor.bat`；
- 冒烟脚本：`scripts/smoke_tcp.bat`、`scripts/smoke_com.bat`；
- **移除**：总线 trace/NodeStatus telemetry、`monitor` 面板、MFD ANSI TUI。它们属于开发期 TUI；VC6 最终界面改为 MFC。节点仍输出逐帧日志。

## 2. 已完成的实测

在 QEMU/KVM 的 Windows XP Professional SP3 虚拟机 + VC6 中已完成：

- `build_vc6.bat`：核心库和 6 个节点 exe 编译链接通过；
- `build_vc6_tests.bat`：单元测试编译链接通过；
- `mil1553_tests`："all mil1553 core tests passed"；
- `mch_api_tests`："all MCH API tests passed"；
- `scripts/smoke_tcp.bat`：`sim_bus` + ADC/INS/MC/MFD/BC 五进程 TCP 链路通过，BC seq 10..50，MFD seq 连续递增；
- `scripts/smoke_com.bat`：QEMU 虚拟串口 COM1↔COM2 通过，BC 用 COM1、MFD 用 COM2，BC seq 10..60，MFD 连续收到帧；
- `scripts/build_mfc_smoke.bat`：最小 MFC 窗口编译并启动成功；
- `scripts/build_vc6_vendor.bat`：用厂商 `Proto_mch.h`/`mchms.lib`、排除 `mch_sim`，编译链接出 4 个 `*_vendor.exe`；尚未接板卡运行。

日志和证据在 `../../docs/evidence/vc6-logs/`，汇总在 `../../docs/evidence/vc6-verification.md`。

## 3. 在本机 Linux 验证 C++98 语法和逻辑

```bash
cd legacy/vc6
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

已通过 5/5。除核心、MCH API、smoke_formal 外，还包含 smoke_recovery 和 mfd_link。后者需要 Python 3；前者需保留项目根目录 scripts/smoke_recovery.sh。

## 4. 在 Windows XP + VC6 构建

方式一（推荐，命令行）：

1. 把整个 `legacy\vc6` 目录复制到 XP 机器/共享目录；
2. 进入目录执行：

```bat
build_vc6.bat
build_vc6_tests.bat
```

脚本会自动设置 `VC6DIR`、PATH、INCLUDE、LIB；默认安装路径为：

```text
C:\Program Files\Microsoft Visual Studio
```

如果实验室安装在别处，设置 `VC6DIR` 后重新运行：

```bat
set VC6DIR=D:\Microsoft Visual Studio
build_vc6.bat
```

产物：

```text
build\lib\mil1553_core.lib
build\bin\sim_bus.exe
build\bin\adc_node.exe
build\bin\ins_node.exe
build\bin\mc_node.exe
build\bin\bc_node.exe
build\bin\mfd_node.exe
build\bin\mil1553_tests.exe
build\bin\mch_api_tests.exe
```

方式二：在 VC6 IDE 中新建 Win32 Console 工程，把 `src\*.cpp` 和 `apps\对应_main.cpp` 加入工程，预处理定义加入 `WIN32;_CONSOLE;_MBCS`，链接 `ws2_32.lib`。MFC 工程同理，链接 `build\lib\mil1553_core.lib` 即可；**核心库与 MFC 工程必须使用相同的 CRT 设置**（当前 batch 使用 `/MD`）。

## 5. XP 虚拟机中跑 1553 仿真

TCP 串口模式：

```bat
start "sim_bus" build\bin\sim_bus.exe --port 55553
start "ADC" build\bin\adc_node.exe --bus-port 55553
start "INS" build\bin\ins_node.exe --bus-port 55553
start "MC"  build\bin\mc_node.exe  --bus-port 55553
start "MFD" build\bin\mfd_node.exe --serial-mode tcp --serial-port 55554
start "BC"  build\bin\bc_node.exe  --bus-port 55553 --serial-mode tcp --serial-port 55554
```

也可以运行 `run_sim_tcp.bat` 自动打开六个控制台窗口。`scripts\smoke_tcp.bat` 会自动启动、等待、收集日志并结束进程。

BC/MFD 会输出 `[BC] seq=...` / `[MFD] seq=...`；ADC/INS/MC 会输出 `t=...` 数据日志。

## 6. 真实 Win32 COM 路径

### 方式 A：com0com（可在实验室用）

1. 在 XP 虚拟机安装 XP 兼容的 com0com；
2. 创建一对虚拟串口，例如 `COM10` ↔ `COM11`；
3. 先启动 `sim_bus` 和三个 RT；
4. MFD 打开 `COM11`，BC 打开 `COM10`：

```bat
build\bin\mfd_node.exe --serial-mode com --com-port COM11 --baud 115200
build\bin\bc_node.exe --bus-port 55553 --serial-mode com --com-port COM10 --baud 115200
```

也可以运行 `run_sim_com.bat COM10 COM11`（默认 COM10/COM11），或使用 `scripts\smoke_com.bat` 后手工改端口。

### 方式 B：QEMU 虚拟串口（本次实测方式）

QEMU 启动参数增加两个串口：

```text
-serial pty -serial pty
```

并通过主机 PTY 中继把两个 QEMU 串口对接。XP 中看到的 COM1/COM2 由 QEMU 16550 模拟，BC 使用 `COM1`，MFD 使用 `COM2`：

```bat
build\bin\mfd_node.exe --serial-mode com --com-port COM2 --baud 115200
build\bin\bc_node.exe --bus-port 55553 --serial-mode com --com-port COM1 --baud 115200
```

`scripts\smoke_com.bat` 使用的就是 COM1/COM2。该方式覆盖 `Win32SerialPort` 的 CreateFile/SetCommState/ReadFile/WriteFile 路径；它不验证真实 RS232 电气层。com0com 与 QEMU 串口都不验证真实波特率精度和真实线缆。

## 7. MFC 工具链 smoke

```bat
scripts\build_mfc_smoke.bat
build\bin\mfc_smoke.exe
```

`mfc_smoke.cpp` 只是一个 `CWinApp` + `CFrameWnd` 空窗口，用来证明 VC6 MFC 头文件、`mfc42.lib` 和 MFC 运行时在 XP 上能编译/启动。实际显示使用 apps/nav_view.cpp；前端组员应复用 `mil1553_core.lib`、`data.hpp`/`serial_frame.hpp` 和节点的业务代码。

## 8. 厂商 SDK 编译/链接检查

把 ExcCD 中以下文件复制到 `C:\sdk`：

```text
Proto_mch.h
Error_mch.h
error_devio.h
flags_mch.h
mchms.lib
mchms.dll
EXC4000MS.dll
```

运行独立构建脚本，无需预先构建仿真库：

```bat
scripts\build_vc6_vendor.bat
```

该脚本：

- 独立编译至 `vendor\obj`，打包 `mil1553_core_vendor.lib`，**排除 `mch_sim.obj`**；
- 用 `/DMIL1553_USE_VENDOR_MCH` 和 `/Ic:\sdk` 编译 `adc/ins/mc/bc` 节点；
- 链接 `c:\sdk\mchms.lib` 和 `ws2_32.lib`；
- 生成 `vendor\bin\adc_vendor.exe`、`ins_vendor.exe`、`mc_vendor.exe`、`bc_vendor.exe`。

`mchms.dll` 运行时依赖 `EXC4000MS.dll`（查看其导入表可见），而 `EXC4000MS.dll` 还需要 ExcCD 驱动和真实板卡。本次只验证了编译/链接，尚未在 1553 板卡上运行。上板时把 `MIL1553_DEVICE_NUM`/`MIL1553_MODULE_NUM` 设置为 ExcConfig 中的设备号/模块号，并安装 ExcCD 驱动。

## 9. 已知限制

- 真实 1553 板卡运行未验证；`*_vendor.exe` 目前仅完成 VC6 编译/链接。
- 已有五个 MFC 参考视图。它们读取同机同角色的最新数据，不直接控制节点。每台机器每种角色只启动一份通信进程。
- 没有 `monitor` 面板和 MFD TUI；MFC 前端由前端组员实现。
- 没有 BM、RT-to-RT、模式码、PingPong、MFT/MMT 精确时序。
- com0com 未安装；COM 已用 QEMU 虚拟串口验证，实验室有必要再补 com0com/真实串口。
- `Win32SerialPort::read_some` 当前按 1 字节、50 ms 超时读取，保证分片解析正确；更高吞吐可改 overlapped I/O 或按字节可用量批量读取。
- VC6 的 `std::string::data()` 等行为与现代 STL 不同；当前代码已避免 `std::vector::data()`。

## 10. 推荐下一步

1. 在 XP 虚拟机确认 `build_vc6.bat` 能重建（已实测）；
2. 用 `scripts\smoke_tcp.bat` 和 `scripts\smoke_com.bat` 做回归；
3. 前端组员可直接修改 apps/nav_view.cpp，或按 kit 说明单独替换节点；
4. 在实验室安装 ExcCD 驱动，用 `*_vendor.exe` 或 MFC 工程接真实 1553 板卡，设置真实设备号/模块号，做 RT1/RT2/RT3、BC、MFD 联调；
5. 真实 RS232 口与最终五台机器部署。
