# 1553B 仿真系统使用手册

- 适用版本：2026-12-16 构建
- 目标读者：开发、测试、演示和验收人员
- 项目级说明见[项目概览](project-overview.md)，详细设计见[架构设计手册](architecture.md)

## 首次运行（无需编译）

1. 在 XP 上把 [组员包](https://github.com/hyh-npu/yanjiu-xunlian/releases/download/v0.1.0/course-xp.zip) 解压到可写目录，如 `C:\NavKit`。确认 `run.bat`、`kit_ctl.vbs`、`nav_view.exe` 和节点 exe 在同一层。需要 WSH、WMI、netstat、MFC42、MSVCP60 和 MSVCRT。
2. 双击 `run.bat`。脚本完成后自行退出。默认启动一个总线、五个业务节点和五个独立显示进程。小屏幕左侧窗口层叠，可点标题栏切换。
3. 确认 BC 三行均为 OK，TX FRAME 递增，MFD 罗盘更新。可对照[实测截图](../artifacts/course-xp/evidence/live.png)。
4. 运行 `stop.bat`。脚本按记录的 PID 和路径清理，手动启动的替换节点或窗口需自行关闭。请勿删除运行中的 PID 文件。

| 组员任务 | 操作 |
|---|---|
| 修改画面 | 保留通信进程，只关闭对应显示，再执行 `nav_view.exe INS` 等启动新界面 |
| 替换一个通信节点 | 先停整套，运行 `run.bat ins` 等命令，角色可选 adc、ins、mc、bc。替换节点连接 55553，替换 BC 还需连接 MFD 的 55554 |
| 替换 MFD | 先让自有 MFD 监听 127.0.0.1:55554，再执行 `run.bat mfd`。BC 连接尝试约 10 秒 |
| 从源码重建 | 见第 4 节。成功构建节点和测试程序后执行 `scripts\package_kit.bat`，在 `build\kit` 内运行 |

[完整参数与排错](../legacy/vc6/kit/README_zh.txt) · [版本证据](course-build.md)

## 1. 两种使用环境

项目有两种构建目标，不要混用源码：

| 环境 | 源树 | 标准 | 用途 |
| --- | --- | --- | --- |
| Linux 开发机 | 仓库根目录 | C++17 / CMake | 开发、TUI、Linux 测试 |
| Windows XP + VC6 | `legacy/vc6/` | C++98 / Win32 | 实验室最终环境、MFC |

> 千万不要把仓库根目录的 C++17 源码直接加到 VC6 工程，也不要期望 VC6 能识别 `std::array`、`std::thread`、`std::filesystem` 等 C++11/17 特性。实验室路线 A 使用 `legacy/vc6` 独立源树。

## 2. 系统要求

### 2.1 Linux

- CMake 3.20 或更高；
- Ninja；
- 支持 C++17 的 GCC/Clang；
- POSIX 线程和本地 TCP（Linux 自带）；
- 可选 `socat`/QEMU 仅用于 VM 和串口验证，不参与正常构建。

### 2.2 Windows XP 实验室环境

- Windows XP Professional SP3；
- Visual C++ 6.0（含 MFC）；
- 32 位 Win32/x86；
- 建议虚拟机的分配：1 GB 内存、10 GiB 磁盘；
- 如需 COM 路径：com0com 虚拟串口对，或 QEMU 的虚拟串口（`COM1`/`COM2`）。

当前 `vm/winxp.qcow2` 已安装 XP SP3 + VC6 + MFC；可直接使用，不必重新安装。

### 2.3 Linux 宿主机上的 VM 支撑（可选）

- QEMU 11.x（KVM）；
- noVNC 静态文件；
- Python 3；
- 可选 `mcopy`/`mtools` 用于提取软盘日志。

## 3. Linux 快速开始

以下命令均从仓库根目录执行。

### 3.1 构建

```bash
cmake -S . -B build -G Ninja
cmake --build build
```

如果目录中已经有旧构建，可以重新运行 `cmake --build build`。

### 3.2 自动测试

```bash
ctest --test-dir build --output-on-failure
```

预期：

- `mil1553_tests`；
- `mch_api_tests`；
- `smoke_multiprocess`；
- `smoke_formal`；

- `smoke_recovery`。

现代版实测 5/5。兼容版另有 `mfd_link`，没有 `smoke_multiprocess`。安装 Python 3 后，在项目根目录执行以下命令复现兼容版 5 项测试。

```bash
cmake -S legacy/vc6 -B legacy/vc6/build -G Ninja
cmake --build legacy/vc6/build
ctest --test-dir legacy/vc6/build --output-on-failure
```

### 3.3 手动启动五进程仿真

按顺序打开终端。默认端口为 55553（1553 仿真总线）和 55554（TCP 串口）。

```bash
# 终端 1
./build/bin/sim_bus --port 55553

# 终端 2-4
./build/bin/adc_node --bus-port 55553
./build/bin/ins_node --bus-port 55553
./build/bin/mc_node  --bus-port 55553

# 终端 5（系统面板）
./build/bin/monitor --port 55553

# 终端 6（MFD；去掉 --plain 使用 TUI）
./build/bin/mfd_node --serial-port 55554 --plain

# 终端 7（最后启动 BC）
./build/bin/bc_node --bus-port 55553 --serial-port 55554
```

也可用：

```bash
./scripts/run_dashboard.sh
```

启动后预期看到：

- `sim_bus` 监听 55553；
- 三个 RT 节点持续输出 `t=...` 数据；
- MFD 输出 `[MFD] seq=...`；
- BC 输出 `[BC] seq=...`；
- monitor 面板显示 RT1/RT2/RT3 的 1553 传输和 MFD 帧。

### 3.4 停止

在各自终端按 `Ctrl+C`，或关闭终端。各节点没有全局守护进程；可以直接结束。

### 3.5 常用参数

| 参数 | 进程 | 默认 | 说明 |
| --- | --- | --- | --- |
| `--port` | sim_bus / monitor | 55553 | 1553 仿真总线端口 |
| `--bind` | sim_bus | 127.0.0.1 | 监听地址 |
| `--bus-port` | ADC/INS/MC/BC/MFD | 55553 | 总线端口 |
| `--bus-host` | ADC/INS/MC/BC/MFD | 127.0.0.1 | 总线地址 |
| `--rate` | ADC/INS/MC | 20 | 数据更新频率 Hz |
| `--serial-port` | BC/MFD | 55554 | TCP 串口端口 |
| `--serial-host` | BC | 127.0.0.1 | TCP 串口目标 |
| `--serial-bind` | MFD | 127.0.0.1 | TCP 串口监听地址 |
| `--period-ms` | BC | 100 | 导航帧发送周期 |
| `--plain` | MFD | 关 | 用逐行日志代替 TUI |

## 4. Windows XP + VC6 快速开始

### 4.1 把源码复制到 XP

把 `legacy\vc6` 整个目录复制到 XP，例如：

```text
C:\1553
```

可以通过虚拟机共享目录、数据光盘或 QEMU 挂载的 ISO 完成。文件复制后不要改变目录结构。

### 4.2 编译

在 XP 中打开命令提示符，执行：

```bat
cd C:\1553
build_vc6.bat
```

脚本会自动把默认安装位置的 VC6 工具链加入 PATH/INCLUDE/LIB。默认路径：

```text
C:\Program Files\Microsoft Visual Studio
```

如果 VC6 安装在别处，先设置：

```bat
set VC6DIR=D:\Microsoft Visual Studio
build_vc6.bat
```

预期输出结尾：

```text
Build complete: build\bin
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
```

### 4.3 编译并运行单元测试

```bat
build_vc6_tests.bat
build\bin\mil1553_tests.exe
build\bin\mch_api_tests.exe
```

预期：

```text
all mil1553 core tests passed
all MCH API tests passed
```

### 4.4 TCP 五进程仿真

最简单的方式：

```bat
run_sim_tcp.bat
```

它会依次打开 `sim_bus`、ADC/INS/MC、MFD、BC 的控制台窗口。

自动回归：

```bat
scripts\smoke_tcp.bat
```

脚本会启动全部进程、等待数秒、收集日志并结束进程。日志在：

```text
C:\1553\logs
```

### 4.5 COM 五进程仿真

#### 方式 A：QEMU 虚拟串口（当前 VM 使用）

QEMU 启动时增加：

```text
-serial pty -serial pty
```

XP 中对应 `COM1` 和 `COM2`。在宿主机上需要把两个 PTY 对接，`vm/pty_relay.py` 可直接使用。XP 中运行：

```bat
scripts\smoke_com.bat
```

该脚本固定使用：

- MFD：`COM2`；
- BC：`COM1`；
- 115200 8-N-1。

#### 方式 B：com0com

1. 在 XP 安装 XP 兼容的 com0com；
2. 创建一对虚拟端口，例如 `COM10` ↔ `COM11`；
3. 执行：

```bat
run_sim_com.bat COM10 COM11
```

参数顺序是 `BC_COM MFD_COM`。如果直接运行 `scripts\smoke_com.bat`，它使用的是 `COM1`/`COM2`，需要先修改脚本中的端口。

### 4.6 正确性检查

正常日志应包含：

```text
[BC] connected to MFD serial (tcp) 127.0.0.1:55554
[BC] seq=10 ...
[BC] seq=20 ...
```

或：

```text
[BC] connected to MFD serial (com) COM1
[BC] seq=10 ...
```

MFD 侧：

```text
[MFD] seq=0 ...
[MFD] seq=1 ...
```

如果 BC 没有连接成功，先确认 MFD 已启动并在监听，再启动 BC。

### 4.7 重启后验证

`build_vc6.bat` 会自动设置环境；新开终端后无需手工 `VCVARS32.BAT`。如果仍然找不到 `cl`，见[故障排查](#8-故障排查)。

## 5. MFC 前端

### 5.1 当前状态

课程界面由 `build_vc6.bat` 生成的 `nav_view.exe` 提供。参数为 ADC、INS、MC、BC 或 MFD。同机显示通过共享快照更新，不额外占用 COM 或注册 RT。仅在诊断 MFC 工具链时使用以下空窗口。

- `legacy/vc6/tests/mfc_smoke.cpp`：`CWinApp` + `CFrameWnd` 空窗口；
- `legacy/vc6/scripts/build_mfc_smoke.bat`：编译链接脚本。

### 5.2 编译并运行 smoke

```bat
scripts\build_mfc_smoke.bat
build\bin\mfc_smoke.exe
```

预期：出现标题为 `VC6 MFC Smoke - Windows XP` 的空白窗口。

该窗口只证明：

- VC6 MFC 头文件可用；
- `mfc42.lib` 可链接；
- MFC 运行时可在 XP 中启动。

它**不是**课程要求的导航 MFD 界面。

### 5.3 正式 MFC 工程的接法

参考[架构设计手册](architecture.md)和[MFC 接入说明](mfc-integration.md)：

- 链接 `legacy\vc6\build\lib\mil1553_core.lib` 或直接加入核心源码；
- 与核心库保持相同的 CRT 设置（当前 `/MD`）；
- 定义 `WIN32`、`_WINDOWS`、`_MBCS`；
- 使用共享 MFC 时定义 `_AFXDLL` 并链接 `mfc42.lib`；
- 使用工作线程或 MFC 定时器读取节点/串口数据；
- 真正发送 1553 命令时复用 `mch_api.hpp`，不要绕过 API 直接操作 `sim_bus`。

## 6. 真实 1553 厂商 SDK 编译检查

### 6.1 准备 SDK

从以下位置复制：

```text
ExcCD\program files\Excalibur\M4K1553MCH Software Tools
```

复制到 XP 的 `C:\sdk`：

```text
Proto_mch.h
Error_mch.h
error_devio.h
flags_mch.h
mchms.lib
mchms.dll
EXC4000MS.dll
```

> 编译/链接检查只需要头文件和 `mchms.lib`。运行前还必须安装 ExcCD 驱动，并让 `mchms.dll` 与它依赖的 `EXC4000MS.dll` 位于系统搜索路径（通常由 ExcCD 安装程序放入 `System32`）。`C:\sdk` 只是编译用的副本，不能代替驱动安装。

### 6.2 构建

从 `legacy/vc6` 独立构建厂商目标。脚本自行编译对象文件，不依赖仿真构建。

```bat
scripts\build_vc6_vendor.bat
```

脚本会：

- 使用 `vendor\obj` 下的对象生成 `vendor\lib\mil1553_core_vendor.lib`，排除 `mch_sim.obj`；
- 定义 `MIL1553_USE_VENDOR_MCH`；
- 编译 `adc/ins/mc/bc` 四个节点；
- 链接 `C:\sdk\mchms.lib` 和 `ws2_32.lib`；
- 生成 `vendor\bin\*_vendor.exe`。

已验证结果为“Vendor SDK compile/link check complete”。注意：

- 这没有验证真实板卡；
- 没有加载真实驱动；
- 厂商进程要求显式十进制 MIL1553_DEVICE_NUM 和 MIL1553_MODULE_NUM。禁止使用 65535。模块号范围 0–3，实际组合须与 ExcConfig 一致。详见[参数拒绝测试](../artifacts/vendor-xp/make.log)。
- 该脚本是最终 MFC 工程包含厂商库时的配置参考。

## 7. Windows XP 虚拟机

### 7.1 现有文件

在仓库外的 `vm/` 目录（详细说明见 [虚拟机说明](user-manual.md)）：

| 文件 | 用途 |
| --- | --- |
| `winxp.qcow2` | 已安装 XP SP3 + VC6 + MFC 的系统盘 |
| `zh-hans_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-74070.iso` | XP 安装 ISO |
| `winnt-floppy.img` | 无人值守安装/日志软盘 |
| `vc6-source.iso` | 源码/脚本传输镜像 |
| `vc6-transfer.iso` | VC6 安装包 + 源码传输镜像 |
| `qemu-monitor.sock` | QEMU HMP 监视器 socket |
| `vc6-logs/` | 原始验证日志 |
| `winxp-*.png` | 安装/测试截图 |

### 7.2 启动 QEMU（VNC + 无界面）

当前 VM 正在运行；不要重复启动。以后需要重启时，在 `vm/` 目录执行（假设 noVNC 静态文件在 `~/novnc`）：

```bash
qemu-system-i386 \
  -enable-kvm -cpu qemu32 -machine pc -m 1024 -smp 1 \
  -drive file=winxp.qcow2,if=ide,index=0,media=disk,format=qcow2 \
  -cdrom /tmp/vc6-source.iso -fda winnt-floppy.img -boot c \
  -nic user,model=rtl8139 -usb -device usb-tablet -vga std \
  -rtc base=localtime \
  -serial pty -serial pty \
  -vnc 127.0.0.1:1,websocket=5701 \
  -monitor unix:$PWD/qemu-monitor.sock,server=on,wait=off \
  -name "Windows XP SP3 VL" >qemu.log 2>&1 &
```

说明：

- `-serial pty -serial pty` 生成两个 PTY；每次启动路径可能变化，查看 `qemu.log` 中的 `char device redirected to /dev/pts/X`；
- `-vnc 127.0.0.1:1,websocket=5701` 的 VNC 端口为 5901，WebSocket 端口为 5701；
- 如果 `-fda` 的软盘镜像被占用，先确认没有旧的 QEMU 实例。

### 7.3 启动 noVNC 页面

如果 noVNC 静态服务器尚未运行：

```bash
nohup python3 -m http.server 6080 --bind 127.0.0.1 --directory $HOME/novnc \
  >/tmp/novnc_http.log 2>&1 &
```

浏览器打开：

```text
http://127.0.0.1:6080/vnc.html?host=127.0.0.1&port=5701&autoconnect=true&resize=scale&path=
```

**`path=` 必须保留为空。** QEMU 的 WebSocket 端点只接受根路径；noVNC 默认路径 `/websockify` 会得到 404，页面显示“无法连接到服务器”。

### 7.4 QEMU 串口中继

QEMU 的两个串口需要宿主机中转，XP 中的 COM1 和 COM2 才是“对接”的。启动：

```bash
nohup python3 vm/pty_relay.py /dev/pts/0 /dev/pts/2 \
  >/tmp/pty_relay.log 2>&1 &
```

按 `qemu.log` 中的实际 PTY 路径替换 `/dev/pts/0` 和 `/dev/pts/2`。变更 QEMU 串口配置后，中继进程也要重启。

### 7.5 在 XP 中操作

- 在 noVNC 页面中点击画面获得键盘/鼠标焦点；
- 打开命令提示符即可执行 `build_vc6.bat`、`scripts\smoke_com.bat` 等；
- 如果 VNC 页面断开，刷新浏览器或重新打开本节的 URL；
- 关机可在 XP 中执行 `shutdown -s -t 0`，或在 QEMU monitor 中发送 `system_powerdown`。

### 7.6 提取日志

XP 中日志默认写到 `C:\1553\logs`。可复制到软盘：

```bat
copy C:\1553\logs\*.log A:\
```

宿主机用 `mtools` 读取软盘镜像：

```bash
mcopy -i vm/winnt-floppy.img ::com_bc.log /tmp/com_bc.log
```

当前 VM 的验证日志已归档到 [evidence/vc6-logs](evidence/vc6-logs/)，无需每次重新提取。

## 8. 故障排查

| 现象 | 先检查什么 |
|---|---|
| LIVE 但 BC 报 INVALID | RT 本地有更新不代表 BC 收到成功应答。查 RT 地址、总线和 BC 端对应状态 |
| DEGRADED | 看 BC 哪行 INVALID。掩码 1、2、4 对应 ADC、INS、MC。恢复该源后确认自动刷新 |
| NO DATA | 先确认同机同角色发布进程存在。MFD 约 500 ms 无新帧会打印 LINK LOST。查 BC 和链路，恢复时应见 LINK RESTORED |
| 窗口关闭后端口仍占用 | 显示和通信是不同进程。用 stop.bat 停止脚本启动的实例，检查手动启动的节点 |
| sim_bus 重启 | 停止整套再启动。TCP 串口重连不等于总线重连 |
| MFD 数据停在旧值 | 确认 BC、MFD 同版，能解析类型 2。数值不变本身不能证明采样冻结 |

### 8.1 `cl` 不是内部或外部命令

1. 不要直接手工运行 `cl`；先执行 `build_vc6.bat`，它会设置 PATH/INCLUDE/LIB；
2. 如仍失败，设置：

```bat
set VC6DIR=C:\Program Files\Microsoft Visual Studio
```

3. 检查：

```bat
dir "%VC6DIR%\VC98\BIN\CL.EXE"
```

4. 如果是全新终端，重新执行 `build_vc6.bat`。

### 8.2 VC6 编译报 C++17 错误

确认进入的是：

```text
C:\1553
```

即 `legacy\vc6` 的内容，而不是仓库根目录的现代 C++17 源码。`std::array`、`std::filesystem`、`std::thread` 等不能直接出现在 VC6 工程中。

### 8.3 MFC 链接失败

- 确认编译参数包含 `/MD`（与核心一致）；
- 共享 MFC 时包含 `/D_AFXDLL`；
- 链接 `mfc42.lib`；
- 不要混用 `/MT` 或旧版 MFC 库；
- `mfc42.dll` 必须存在于目标 XP 系统。

`scripts\build_mfc_smoke.bat` 是一个最小可工作的命令示例。

### 8.4 COM 打开失败

检查：

1. 端口号是否存在：`COM1`/`COM2`（QEMU）或 `COM10`/`COM11`（com0com）；
2. 端口是否被其他程序占用；
3. BC 和 MFD 是否使用了一对互相对接的端口；
4. MFD 是否先于 BC 启动；
5. `scripts\smoke_com.bat` 固定为 `COM1`/`COM2`，com0com 环境请改脚本或手工运行；
6. QEMU 中两个串口已由 `-serial pty -serial pty` 创建，宿主机 PTY 中继已运行。

### 8.5 noVNC 显示“无法连接到服务器”

- 检查 QEMU 进程和端口：

```bash
ss -ltnp | grep -E '5901|5701|6080'
```

- 确认 URL 中有 `path=` 且为空；
- 确认 noVNC 静态服务器（6080）和 QEMU WebSocket（5701）都在运行；
- 重新加载页面。

### 8.6 端口被占用

Linux：

```bash
ss -ltnp | grep -E '55553|55554|5901|5701|6080'
```

Windows XP：

```bat
netstat -ano | findstr "55553 55554"
taskkill /F /IM bc_node.exe
taskkill /F /IM mfd_node.exe
taskkill /F /IM adc_node.exe
taskkill /F /IM ins_node.exe
taskkill /F /IM mc_node.exe
taskkill /F /IM sim_bus.exe
```

### 8.7 COM 有日志但没有数据

- 检查中继程序是否能打开两个 PTY；
- 检查 XP 中 BC 使用 COM1、MFD 使用 COM2（或按实际中继修改）；
- 检查 `-serial pty` 的两个 PTY 路径是否与中继一致；
- 先启动 MFD，再启动 BC；
- 查看 `qemu.log` 和 `C:\1553\logs\com_mfd.log`。

### 8.8 `sim_bus` 启动失败

- 端口 55553 被占用；
- 上一次没有清理干净，先结束旧的 `sim_bus.exe`；
- 网络防火墙或绑定地址错误（默认为 `127.0.0.1`）。

## 9. 测试与证据

### 9.1 Linux 回归

```bash
cmake --build build
ctest --test-dir build --output-on-failure
```

实时运行：

```bash
./scripts/smoke_multiprocess.sh
./scripts/smoke_formal.sh
```

### 9.2 Windows XP 回归

以下旧版 smoke 脚本按进程映像名清理，只适合没有其他同名程序的隔离测试机。组员日常联调使用运行包的 run.bat 和 stop.bat。

```bat
build_vc6.bat
build_vc6_tests.bat
build\bin\mil1553_tests.exe
build\bin\mch_api_tests.exe
scripts\smoke_tcp.bat
scripts\smoke_com.bat
```

### 9.3 证据位置
- [当前版本日志和截图](course-build.md)
- [早期 VC6 验证记录](evidence/vc6-verification.md)

- [VC6 日志](evidence/vc6-logs/)
- [截图](evidence/screenshots/)
- [验收检查表](acceptance.md)

## 10. 常见演示流程

### 10.1 Linux 演示（推荐用于开发过程）

1. 终端 1：`./build/bin/sim_bus`
2. 终端 2-4：ADC/INS/MC
3. 终端 5：`./build/bin/monitor`
4. 终端 6：`./build/bin/mfd_node`
5. 终端 7：`./build/bin/bc_node`
6. 观察 monitor 的三条 RT 传输和 MFD 的递增 seq。

### 10.2 Windows XP 演示（当前交付环境）

1. 在解压目录运行 `run.bat`，说明当前为软件总线和 TCP 串口。
2. 展示 ADC、INS、MC 的动态数据，核对 BC 的三个 RT 和 MFD 航向。
3. 运行 `stop.bat`，再执行 `run.bat ins`，展示 INS 缺失时高度和航路点仍在更新。
4. 在同目录启动 `ins_node.exe`，核对罗盘恢复。手动关闭该节点，再执行 `stop.bat`。
5. COM 演示单独进行。说明使用的是虚拟串口还是物理串口，按[记录模板](lab-run-template.md)留证。

### 10.3 演示前检查清单

- [ ] `build_vc6.bat` 成功；
- [ ] 两个单元测试都通过；
- [ ] `sim_bus` 启动成功；
- [ ] 三个 RT 都已注册；
- [ ] MFD 先于 BC 启动；
- [ ] BC seq 递增；
- [ ] MFD seq 递增且数据变化；
- [ ] 演示前清理旧进程，避免端口占用。

## 11. 清理与卸载

- Linux：删除 `build/` 后重新配置即可；不要删除源码；
- XP：删除 `C:\1553\build` 可以强制重新编译，删除 `C:\1553\logs` 可以清理日志；
- 虚拟机：`vm/winxp.qcow2` 是系统盘，不要误删；
- `docs/evidence` 是验证证据，不建议在演示前清理。

## 12. 速查卡

```text
Linux 构建:   cmake -S . -B build -G Ninja && cmake --build build
Linux 测试:   ctest --test-dir build --output-on-failure
XP 构建:      cd C:\1553 && build_vc6.bat
XP 单测:      build\bin\mil1553_tests.exe && build\bin\mch_api_tests.exe
XP 启动:      run.bat
XP 停止:      stop.bat
XP 打包:      build_vc6_tests.bat && scripts\package_kit.bat
XP COM:       scripts\smoke_com.bat
XP MFC smoke: scripts\build_mfc_smoke.bat && build\bin\mfc_smoke.exe
厂商检查:     scripts\build_vc6_vendor.bat
noVNC:        http://127.0.0.1:6080/vnc.html?host=127.0.0.1&port=5701&autoconnect=true&resize=scale&path=
```

---

维护提示：运行命令、端口、默认路径发生变化时，修改本手册和 [项目概览](project-overview.md) 的对应章节，并在 [验收检查表](acceptance.md) 登记新的验证结果。
