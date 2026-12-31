# 研究训练 · 导航 MFD 与 1553B 总线仿真

我们要在一块导航屏上显示飞机的航向、高度、速度和航路点。三个程序模拟机载设备，一个程序负责依次取数，最后一个程序把数据画在屏幕上。**第一次参加联调，先让画面动起来，再试着断开一个数据源。**

![XP 上的总线状态和导航页面](artifacts/course-xp/evidence/live.png)

## 第一次运行

1. 登录获得授权的 GitHub 账号，打开 [组员下载页](https://github.com/hyh-npu/yanjiu-xunlian/releases/tag/v0.1.0)，在 Assets 中只下载 **course-xp.zip**。GitHub 的 Source code 不含可执行程序。
2. 把压缩包带到已有的 XP SP3 x86 环境，完整解压到可写目录。在包含 run.bat 的文件夹里双击它。无需安装板卡驱动。依赖和排错见[使用手册](docs/user-manual.md)。
3. 查看 BC 窗口的三行是否为 OK，TX FRAME 是否在增加，再看 MFD 罗盘是否转动。小屏幕上点击左侧标题栏可以切换窗口。
4. 双击 stop.bat 停止整套。单独关闭一个画面只会关闭显示，通信进程仍在运行。

没有 XP 环境时，先看下方实验截图。Linux 可以按后文命令运行控制台版，无法直接显示 XP 的 MFC 窗口。

## 数据从哪里来

| 角色 | 负责什么 | 改代码从哪里看 |
|---|---|---|
| ADC · RT1 | 模拟气压高度、空速、攻角等大气数据 | [ADC](legacy/vc6/apps/adc_node_main.cpp) |
| INS · RT2 | 模拟航向、姿态、经纬度和速度 | [INS](legacy/vc6/apps/ins_node_main.cpp) |
| MC · RT3 | 提供航路点、距离和方位 | [MC](legacy/vc6/apps/mc_node_main.cpp) |
| BC · 总线控制器 | 轮询三个远程终端 RT，每 100 ms 发送一帧导航数据 | [BC](legacy/vc6/apps/bc_node_main.cpp) |
| MFD · 多功能显示器 | 接收并校验导航帧，显示数据和故障状态 | [收帧](legacy/vc6/apps/mfd_node_main.cpp) · [绘图](legacy/vc6/apps/nav_view.cpp) |

软件模式下，sim_bus 模拟 RT 和 BC 之间的 1553B 总线，BC 到 MFD 用 TCP 模拟串口。五个显示进程各自读取同机节点的快照。**只改画面可以直接从绘图文件开始。**

## 试一次故障恢复

先停掉整套，在运行包目录打开命令提示符，执行 `run.bat ins`。这里的 ins 表示**留出 INS 给你接入**。确认航向和位置消失，高度仍更新。再执行 `ins_node.exe`，观察罗盘恢复。结束时关闭手动启动的 INS，再运行 stop.bat。

| INS 缺失 | INS 恢复 |
|---|---|
| ![航向不可用](artifacts/course-xp/evidence/ins-out.png) | ![航向恢复](artifacts/course-xp/evidence/ins-back.png) |

## 接手开发

- **开始前**先看[组员协作说明](CONTRIBUTING.md)。XP 使用 legacy/vc6 下的 C++98 代码，根目录的 C++17 版用于 Linux 对照测试。
- **查看进度**请读[实测记录](docs/course-build.md)。目前通过了软件总线与虚拟串口联调。真实板卡、物理串口及 30 分钟连续运行尚未验收。
- **准备上机**先看[硬件手册](docs/hardware-integration.md)，按[联调记录模板](docs/lab-run-template.md)记下设备与实测结果。仓库不提供系统镜像、VC6、厂商 SDK 或驱动。

## 文档导航

- 项目级总览：[docs/project-overview.md](docs/project-overview.md)
- 完整使用手册：[docs/user-manual.md](docs/user-manual.md)
- 文档索引：[docs/README.md](docs/README.md)
- 架构设计：[docs/architecture.md](docs/architecture.md)
- 验收检查：[docs/acceptance.md](docs/acceptance.md)
- MFC 接入：[docs/mfc-integration.md](docs/mfc-integration.md)
- 真实硬件对接：[docs/hardware-integration.md](docs/hardware-integration.md)
- VC6 验证证据：[docs/evidence/](docs/evidence/)

## 当前状态

已完成仿真主线（Linux 开发环境实测）：

- `legacy/vc6` 提供了 C++98/Win32 兼容实现和 VC6 构建脚本（`build_vc6.bat`），已在 XP 虚拟机 + VC6 实测通过。

- [x] 1553B 命令字/状态字编解码与奇校验
- [x] ADC/INS/MC 数据模型与 16-bit word 打包
- [x] RS232 风格帧编解码、CRC-16/CCITT-FALSE、分片/坏帧重同步
- [x] 跨平台阻塞 TCP（Linux POSIX / Windows Winsock2）
- [x] `sim_bus` 注册、路由、超时、错误注入入口、传输 trace
- [x] MCH API 兼容子集 `mch_sim`：BC 命令堆栈、RT 数据表、数据块、状态/错误
- [x] ADC/INS/MC/BC/MFD 五个独立进程，RT 数据动态变化
- [x] BC 组帧经 TCP 串口仿真发给 MFD，MFD 解析并显示导航页
- [x] 总线监视器与 MFD 文本 TUI、结构化终端日志
- [x] 单元测试和两个多进程冒烟脚本
- [x] VC6/XP 实际编译链接与运行验证（核心/节点/测试/COM/MFC smoke/厂商 SDK 编译链接）
- [x] 厂商 `proto_mch.h` + `mchms.lib` 的 VC6 编译链接检查（无板卡运行）
- [x] XP 五个独立 MFC 参考视图、单角色替换、INS 与 BC 中断恢复、虚拟 COM 联调

仍是外部/后续项：

- [ ] 五个正式 MFC 前端窗口（由前端组员负责；现有五个独立 MFC 参考视图，待组员验收）
- [ ] 真实 1553 板卡、真实 COM 口和厂商 `mchms.lib` 现场联调（厂商库的 VC6 编译/链接已通过）
- [ ] Windows/VS2022 实际编译验证（现代版）
- [ ] 若验收要求同进程，需将显示与节点集成。当前通过同机共享内存连接。
- [ ] BM、RT-to-RT、模式码、PingPong、完整重试、双总线
- [ ] BC MFT/MMT 精确时序（当前用仿真循环间隔近似）

## 构建

Linux：

```bash
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

> 实验室最终环境是 Windows XP + VC++ 6.0；请使用 `legacy/vc6/build_vc6.bat`。下面的 VS2022/CMake 流程只用于现代 C++17 开发版。

Windows（VS2022，Win32/x86，现代开发版）：

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A Win32
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

> ExcCD 中的 `mchms.lib`/`mchms.dll` 是 32 位，驱动也是 32 位；真实软件构建应使用 Win32 配置。

## 运行完整仿真系统

请先启动 `sim_bus`，再启动三个 RT，再启动 MFD，最后启动 BC：

```bash
# 终端 1
./build/bin/sim_bus --port 55553

# 终端 2–4
./build/bin/adc_node --bus-port 55553
./build/bin/ins_node --bus-port 55553
./build/bin/mc_node --bus-port 55553

# 终端 5（系统面板 TUI；显示五个节点、总线状态和传输数据）
./build/bin/monitor --port 55553

# 终端 6（MFD TUI；加 --plain 可输出逐行日志）
./build/bin/mfd_node --serial-port 55554

# 终端 7
./build/bin/bc_node --bus-port 55553 --serial-port 55554
```

其中：

- `adc_node` 对应 RT1，`ins_node` 对应 RT2，`mc_node` 对应 RT3；
- BC 的命令堆栈每 20ms 执行一轮，持续读取三个 RT；
- BC 每 100ms 经 TCP 串口向 MFD 发一帧导航数据；
- MFD 进行 RS232 帧解析、CRC 校验和导航页文本显示；
- `monitor` 读取 `sim_bus` 的 trace 和 BC/MFD telemetry，作为系统面板显示节点状态。

一条命令启动完整系统并进入实时面板：

```bash
./scripts/run_dashboard.sh
```

面板实时显示 ADC/INS/MC 最新数据、BC/MFD 状态、总线统计和最近 10 条 1553 传输。实际运行截取的界面（为阅读加了配色）：

![系统面板 TUI](artifacts/tui_dashboard.png)

一条命令验证核心链路：

```bash
./scripts/smoke_multiprocess.sh   # 传输层：sim_bus + 3 RT + BC
./scripts/smoke_formal.sh         # 正式链路：sim_bus + ADC/INS/MC/BC/MFD + monitor
```

## 配置

| 环境变量 / 参数 | 作用 | 默认 |
| --- | --- | --- |
| `MIL1553_SIM_BUS_HOST` / `--bus-host` | sim_bus 地址 | `127.0.0.1` |
| `MIL1553_SIM_BUS_PORT` / `--bus-port` | sim_bus 端口 | `55553` |
| `--serial-port` | BC/MFD 的 TCP 串口仿真端口 | `55554` |
| `--serial-bind` | MFD 串口监听地址；跨机仿真设为 `0.0.0.0` | `127.0.0.1` |
| `MIL1553_SIM_BC_LOOP_MS` | 仿真 BC 命令堆栈循环间隔；0 表示不额外延时 | `20` |
| `MIL1553_DEVICE_NUM` | 传给 `Init_Module_MCH` 的设备号；仿真默认 `SIMULATE` | `65535` |
| `MIL1553_MODULE_NUM` | 模块号 | `0` |

真实硬件模式需把设备号改为 ExcConfig 中配置的值，并链接厂商 `mchms.lib`。当前仓库的 `mch_api.hpp` 可通过 `MIL1553_USE_VENDOR_MCH` 切到厂商头文件；`legacy/vc6` 还提供了 `scripts/build_vc6_vendor.bat`，已在 VC6 中完成厂商头文件/库的编译和链接检查（尚未上板运行）。真实模式还需要提供 Win32 COM 串口实现，不能继续使用 TCP 串口仿真。

## 目录

- `docs/README.md`：文档索引和阅读顺序
- `docs/project-overview.md`：完整项目文档（背景、需求、架构、协议、状态、风险、分工）
- `docs/user-manual.md`：完整使用手册
- `docs/architecture.md`：架构设计手册
- `docs/acceptance.md`：当前验收项和验证命令
- `docs/evidence/`：VC6/XP 验证记录、日志、截图
- `docs/mfc-integration.md`：MFC 前端如何复用节点业务
- `docs/hardware-integration.md`：真实板卡/COM 对接步骤与硬件测试计划
- `legacy/vc6/`：VC++ 6.0 / Windows XP 的 C++98 兼容实现与构建脚本
- `include/mil1553/`：公共头文件
- `src/`：核心库实现
- `apps/`：`sim_bus`、MCH 节点、TUI/监视器
- `tests/`：单元测试
- `scripts/`：冒烟测试脚本

## 工具链和第三方资料

- C++17，CMake 3.20+，无强制第三方 C++ 依赖。
- 真实硬件的 API 以 `ExcCD/program files/Excalibur/M4K1553MCH Software Tools` 的 SDK 为准，不拷贝其源码到本仓库。
- 当前仿真不需要加载厂商驱动。
- 正式 MFC 前端、真实板卡运行和真实 COM 现场部署仍属于本仓库之外的外部验收项；VM 软件环境见 [虚拟机说明](docs/user-manual.md)。
