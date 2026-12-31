# 仿真子项目验收检查表

> 最新可运行版本见 [XP 组员版与验证结果](course-build.md)。下文的历史状态和待办以该记录为准。

> 本期交付以 [XP 与 Excalibur 整体方案](xp-delivery.md) 为准。现场使用[联调记录模板](lab-run-template.md)。

> 通过范围为软件仿真和虚拟串口。现场使用[联调记录模板](lab-run-template.md)，逐项记录设备、版本和复测结果。

## 1. 课程要求对照

| 课程要求 | 当前实现 | 状态 |
| --- | --- | --- |
| 五个软件各有界面 | ADC、INS、MC、BC、MFD 各有独立 nav_view 进程 | XP 已联调，待确认是否要求界面与通信同进程 |
| 各 RT 数据动态变化 | ADC/INS/MC 节点以 20Hz 内部更新，BC 每 20ms 轮询 | 已实现 |
| MFD 动态显示 | MFD 解析 RS232 帧并显示导航数据 | 已实现（TUI/控制台） |
| BC 完成通信调度 | BC 命令堆栈轮询 RT1/RT2/RT3，经 `Run_BC_MCH` 启动 | 已实现（MFT 精确时序待补） |
| 系统面板 | monitor 日志显示 ADC/INS/MC 数据、BC/MFD 状态、总线统计和最近传输 | 现代树已实现 |
| 1553B 通信 | `sim_bus` + MCH API 子集 + 命令/状态/数据字 | 已实现，逻辑级仿真 |
| RS232 通信 | BC→MFD 的 RS232 帧/CRC；TCP 与 Win32 COM 两种传输 | 两种传输均已实测 |
| VC++/MFC | XP SP3、VC6、C++98、Win32 | 五窗口实测，见[截图](../artifacts/course-xp/evidence/live.png) |

## 2. 路线 A（VC6/XP）状态

已在 QEMU 的 Windows XP Professional SP3 虚拟机中完成：

- VC6 安装（VC98/MFC 完整工具链）；
- `build_vc6.bat` 编译核心库与 6 个节点 exe；
- `build_vc6_tests.bat` 编译单元测试；
- 核心测试与 MCH API 测试通过；
- 五进程 TCP 链路通过；
- 五进程 COM 链路通过（QEMU 虚拟 UART COM1↔COM2 + 主机 PTY 中继，覆盖 `Win32SerialPort` 的 CreateFile/SetCommState/ReadFile/WriteFile 路径）；
- 五个 MFC 窗口已启动，验证 INS 和 BC 掉线恢复；
- 用厂商 `Proto_mch.h`/`mchms.lib` 编译链接出 4 个 `*_vendor.exe`，排除了 `mch_sim`；尚未接板卡运行。

证据与日志在 `docs/evidence/vc6-logs/`，汇总在 `docs/evidence/vc6-verification.md`。

## 3. 实测命令

Linux（现代 C++17）：

```bash
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

Linux（C++98 兼容树）：

```bash
cd legacy/vc6
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

最近一次验证：

- [现代版 5/5](../artifacts/course-xp/evidence/modern.log) 与 [兼容版 5/5](../artifacts/course-xp/evidence/legacy.log) 都含 RT 恢复测试。兼容版 mfd_link 依赖 Python 3。
- XP 两项单测和厂商分离构建通过。厂商参数拒绝测试覆盖缺失配置、设备号 65535、模块号 4。见[原始日志](../artifacts/vendor-xp/make.log)。

Windows XP 内：

```bat
build_vc6.bat
build_vc6_tests.bat
build\bin\mil1553_tests.exe
build\bin\mch_api_tests.exe
scripts\package_kit.bat
scripts\build_vc6_vendor.bat
```

## 4. 手工验收演示

XP 使用组员包运行 `run.bat`，检查三源与罗盘，再按[手册第 10.2 节](user-manual.md)演示缺少 INS 及恢复。记录结果时区分 TCP、虚拟 COM 和物理串口。

以下为 Linux 现代版演示。

1. 启动 `sim_bus`。
2. 启动 ADC/INS/MC 三个 RT 节点。
3. 启动 `monitor`（现代树开发期 TUI）观察 1553 传输。
4. 启动 `mfd_node` 等待 BC 连接（TUI 或控制台）。
5. 启动 `bc_node`。
6. 观察：
   - monitor 每轮显示 RT1/RT2/RT3 三条传输；
   - MFD 的 `seq` 递增，姿态/大气/航路数据连续变化；
   - 三个 RT 节点终端有数据更新日志。

## 5. 尚未满足真实课程验收的项

- **界面验收**：核对课程页面要求和程序边界。独立视图与同进程嵌入需要分别确认。
- **真实硬件**：EXC-1553PCI/MCH 板卡、真实驱动、RS232 COM 和五台机器的部署未在本环境验证。
- **厂商库运行**：`*_vendor.exe` 已通过编译、链接及非法配置拒绝测试，未在板卡上运行；需要设置真实设备号/模块号并安装 ExcCD 驱动。
- **com0com**：COM 测试使用 QEMU 的虚拟串口；com0com 未安装，但经过的 Win32 API 路径相同。
- **Windows/VS2022**：现代树尚无 VS2022 实际编译日志。使用 ExcCD 的 32 位库时应使用 Win32/x86。
- **BC 精确时序**：当前用仿真循环延时（`MIL1553_SIM_BC_LOOP_MS`）近似；MFT/MMT 命令堆栈时序未实现。
- **高级 1553 功能**：BM、RT-to-RT、模式码、PingPong、重试、双总线未实现。
- **中断日志**：`Set_Interrupt_Mask_MCH`/`Wait_For_Interrupt_MCH` 只是兼容占位；RT 访问通过 `Get_Datablk_Accessed_MCH` 轮询。

## 6. 外部验收前必须确认

1. 老师是否要求真实 1553/RS232 硬件演示。
2. 实验室板卡型号、SDK 版本、Windows 位数和 COM 口。
3. 最终五个 MFC 程序的边界：每个节点一个程序，还是集成程序。
4. BC 是否要求 MFT/MMT 精确周期、RT 动态更新是否需要 PingPong/多缓冲。
5. 真实模式是否需要 BM 通道获取完整总线 trace。

## 7. 已知设计差异

- 仿真里的 `sim_bus` 是软件总线；真实模式无此进程。
- 1553B 只模拟到命令/状态/数据字和传输语义，不模拟 Manchester 编码、电气层和微秒级总线时序。
- `sim_bus` 只允许一个 BC；真实总线也只有一个 BC，但当前实现不模拟多 BC 仲裁。
- MCH API 的 `Init_Module_MCH` 仿真只维护一个模块实例（句柄 0）；每个节点进程只用一个模块。
- `Read_Datablk_MCH` 按厂商接口返回“Message Info + Time-Tag + 32 words”；`Load_Datablk_MCH` 按厂商接口从调用方读取 32 words。
