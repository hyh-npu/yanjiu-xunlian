# 1553B 导航 MFD 仿真系统项目文档

- 文档版本：1.0
- 编写日期：2026-12-16
- 对应课程：2026 年研究训练，题目（2）“导航 MFD 画面的设计”
- 当前状态见[课程联调版](course-build.md)。五个 MFC 视图已联调，实物与长稳测试待完成。
- 文档定位：项目级总览和交付说明；逐步操作见[使用手册](user-manual.md)，模块细节见[架构设计手册](architecture.md)

## 1. 文档阅读顺序

| 顺序 | 文档 | 用途 |
| --- | --- | --- |
| 1 | 本文件 | 了解背景、范围、架构、协议、状态和风险 |
| 2 | [使用手册](user-manual.md) | 在 Linux 或 Windows XP/VC6 中构建、运行、测试和排错 |
| 3 | [架构设计手册](architecture.md) | 查看设计原则、MCH API、wire protocol 和实现细节 |
| 4 | [验收检查表](acceptance.md) | 对照课程要求和实际验证证据 |
| 5 | [MFC 接入说明](mfc-integration.md) | 前端组员复用核心库、接入 MFC |
| 6 | [硬件对接说明](hardware-integration.md) | 真实板卡、驱动、COM 和现场联调计划 |
| 7 | [VC6 验证记录](evidence/vc6-verification.md) | 查看 Windows XP + VC6 的实测证据 |

## 2. 项目背景

课程要求基于数字仿真完成一项综合航电系统功能开发，题目（2）为“导航 MFD 画面的设计”。系统拓扑如下：

```mermaid
flowchart LR
    ADC["RT1 / ADC\n大气数据计算机"] ---|1553B| BC["BC\n显控处理机"]
    INS["RT2 / INS\n惯性导航"] ---|1553B| BC
    MC["RT3 / MC\n任务计算机"] ---|1553B| BC
    BC -- RS232 --> MFD["MFD\n导航显示器"]
```

角色定义：

- RT1 = ADC：攻角、侧滑角、马赫数、真空速、气压高度；
- RT2 = INS：俯仰角、横滚角、航向角、速度、经度、纬度；
- RT3 = MC：航路点、状态、距离、方位（工程扩展字段）；
- BC：完成 1553B 调度和 RS232 发送；
- MFD：接收 BC 数据并完成导航画面显示。

课程给出的硬性要求：

- 4 人一组；
- 每个软件均有 MFC 界面显示数据；
- 各 RT 的传感器数据动态变化；
- 显示模块完成数据动态显示；
- BC 完成通信调度；
- 使用 VC++；
- 涉及 1553B、RS232、多线程和画面动态显示；
- 成果形式为设计报告（50%）和仿真软件演示（50%）；
- 2027 年 1 月 15 日前完成设计报告及仿真软件演示验收。

课程 PDF 未规定：

- 1553B 数据字表；
- 航路点等 MC 字段的具体含义；
- RS232 波特率和具体帧格式；
- 每个节点必须使用哪一款 VC++ 版本。

因此，本项目的字表、导航帧和 1553B 子地址映射属于**项目内部冻结草案**，需要在设计报告和演示前由组内确认。

## 3. 项目目标与边界

### 3.1 目标

1. 在没有 1553 板卡的环境中，用五个独立进程跑通 BC、ADC、INS、MC、MFD 的完整数据链。
2. 用 `sim_bus` 替代物理 1553 总线，用 TCP 或 Win32 COM 替代真实 RS232。
3. 节点业务代码按 Excalibur MCH API 编写，并保留切换到厂商 `mchms.lib` 的构建路径。
4. 为每个节点保留可替换的显示壳，最终由 MFC 前端接管显示。
5. 在 Windows XP + VC++ 6.0 + MFC 环境中能够实际编译和运行。

### 3.2 当前实现边界

已实现：

- 1553B 命令字、状态字解码与奇校验；
- ADC/INS/MC 数据模型和 16-bit word 打包；
- RS232 风格帧编解码、CRC-16/CCITT-FALSE、分片/粘包处理和坏帧重同步；
- 跨平台阻塞 TCP（Linux POSIX / Windows Winsock2）；
- `sim_bus` 注册、路由、超时和错误返回；
- MCH API 仿真子集（BC 命令堆栈、RT 数据表、数据块读写）；
- ADC/INS/MC/BC/MFD 五个独立进程；
- BC 组帧经 TCP 或 Win32 COM 发送给 MFD；
- 现代开发树的 TUI 系统面板、Linux 测试脚本、工程验收记录；
- VC6 C++98 兼容树；
- 五个 MFC 实时视图、RT 和 BC 中断恢复、厂商库独立构建及无效配置拒绝。

尚未实现：

- 若课程要求窗口与通信同进程，仍需集成；
- 真实 1553 板卡上的运行联调；
- 真实 RS232 电气层和五台机器部署；
- BM、RT-to-RT、完整模式码、PingPong、双总线、完整重试；
- MFT/MMT 精确时序；
- 完整的故障注入面板和长期稳定性测试；
- Windows/VS2022 现代树实际编译验证。

## 4. 技术路线与关键决策

### 4.1 双技术栈

| 技术栈 | 位置 | 标准 | 用途 |
| --- | --- | --- | --- |
| 现代开发树 | 仓库根目录 | C++17 / CMake 3.20 | Linux 开发、协议测试、五进程仿真、TUI |
| 实验室路线 A | `legacy/vc6/` | C++98 / Win32 / VC6 | Windows XP + VC++ 6.0 + MFC 交付 |

### 4.2 为什么做 C++98 移植

实验室最终环境为 Windows XP + VC++ 6.0，不能直接编译现代 C++17 代码。项目采用“路线 A”：将核心和节点改写成 C++98 语法，补充 Win32 兼容层，再用批处理构建。

移植要点：

- `std::array` → `Array<T,N>`；
- `std::thread`/`std::mutex`/`std::atomic`/`std::condition_variable` → 兼容层；
- `std::shared_ptr`/`std::unique_ptr`/`std::optional`/`std::function` 被替换或移除；
- `enum class` 改为带前缀的普通枚举；
- `constexpr`、`nullptr`、`override`、`final`、`noexcept` 用兼容宏处理；
- `std::vector::data()` 等 VC6 STL 差异被规避；
- VC6 下 `std::size_t`、`std::memcpy` 等 C 库名称改为全局名称；
- Windows 分支使用 Winsock2、CRITICAL_SECTION/Event、`_beginthreadex`、`CreateFileA` 串口。

重要原则：**不要在 VC6 工程中加入现代 C++17 源码**。路线 A 是独立源树，不是用 C++17 编译器生成 DLL 再给 VC6 调用。

### 4.3 多进程约束

仿真时五个业务进程通过独立 sim_bus 交换总线数据。XP 另有五个 nav_view.exe 实例读取本机快照，显示路径不参与调度。

## 5. 总体架构

### 5.1 进程视图

```mermaid
flowchart TB
    subgraph Sim["仿真模式"]
        Bus["sim_bus.exe\n1553B 虚拟总线"]
        ADC["adc_node.exe\nRT1 / ADC"]
        INS["ins_node.exe\nRT2 / INS"]
        MC["mc_node.exe\nRT3 / MC"]
        BC["bc_node.exe\nBC"]
        MFD["mfd_node.exe\nMFD"]
        ADC --- Bus
        INS --- Bus
        MC --- Bus
        BC --- Bus
        BC -- "TCP 或 COM\nRS232 帧" --> MFD
    end
```

真实模式：

```mermaid
flowchart LR
    ADC["ADC RT1\n本机 1553 板卡"] ---|真实 1553B| BC["BC\nBC 模式板卡"]
    INS["INS RT2\n本机 1553 板卡"] ---|真实 1553B| BC
    MC["MC RT3\n本机 1553 板卡"] ---|真实 1553B| BC
    BC -- "真实 RS232" --> MFD["MFD\n本机 COM"]
```

真实模式不启动 `sim_bus`；BC/ADC/INS/MC 通过厂商 API 访问各自的 1553 板卡，BC/MFD 通过真实 COM 连接。

### 5.2 进程职责

| 进程 | 角色 | 1553 模式 | RS232 模式 | 主要输出 |
| --- | --- | --- | --- | --- |
| `sim_bus` | 虚拟总线 | 仅仿真 | 无 | 路由、注册、Trace/错误（现代树） |
| `adc_node` | RT1 | RT | 无 | 攻角、侧滑角、马赫数、真空速、气压高度 |
| `ins_node` | RT2 | RT | 无 | 俯仰、横滚、航向、速度、经度、纬度 |
| `mc_node` | RT3 | RT | 无 | 航路点、状态、距离、方位 |
| `bc_node` | BC | BC | TCP 或 Win32 COM | 轮询 RT、组导航帧、日志 |
| `mfd_node` | 显示 | 无 | TCP 或 Win32 COM | 导航快照、TUI/日志 |
| `monitor` | 系统面板 | 仅接收 | 无 | 现代树的节点状态和 1553 trace |

### 5.3 启动顺序

仿真模式：

1. `sim_bus`；
2. ADC/INS/MC；
3. MFD（先监听串口/等待连接）；
4. BC（最后启动）。

说明：

- `mfd_node` 在 TCP 模式下先监听，等待 BC 连接；
- BC 连接失败时会按短间隔重试；
- 五个进程均运行后才产生稳定的导航数据。

### 5.4 串口与传输边界

- 现代树：BC/MFD 只用 TCP 原始字节流。
- 路线 A：BC/MFD 支持 `--serial-mode tcp|com`；COM 使用 `Win32SerialPort`。
- RS232 帧格式和 CRC 与传输层无关，TCP 和 COM 共用同一套增量解析器。
- 1553B 与 RS232 是两条独立链路：MFD 不参与 1553 总线。

## 6. 数据契约

### 6.1 1553 数据映射

| RT | 子地址 | 方向 | 字段 | 字数 |
| --- | --- | --- | --- | --- |
| RT1 ADC | 1 | RT→BC | alpha、beta、mach、true_airspeed、pressure_altitude | 10 |
| RT2 INS | 1 | RT→BC | pitch、roll、heading、speed、latitude、longitude | 12 |
| RT3 MC | 1 | RT→BC | waypoint_id、flags、distance_nm、bearing_deg | 6 |

字段类型：

- ADC 5 个 `float`；
- INS 6 个 `float`；
- MC 两个 `u16`（waypoint_id、flags）和两个 `float`（distance_nm、bearing_deg）；
- 每个 `float` 占 2 个 word，高 16 位在前、低 16 位在后；
- `Word` 定义是 `std::uint16_t`，命令/状态字使用 16 位字段。

### 6.2 导航快照

`NavSnapshot`（现代树 [`data.hpp`](../include/mil1553/data.hpp)）：

| 字段 | 含义 |
| --- | --- |
| `adc` | 最新 ADC 数据（10 words） |
| `ins` | 最新 INS 数据（12 words） |
| `mc` | 最新 MC 数据（6 words） |
| `sequence` | BC 发送序号，递增 |
| `timestamp_ms` | BC 启动后的毫秒时间戳 |

`NavSnapshot` 不携带有效位。显示端应同时检查 CRC、帧类型和数据源失效标记，详见 [MFC 接入](mfc-integration.md#rt-recovery)。

### 6.3 更新频率

| 项目 | 默认值 | 位置 |
| --- | --- | --- |
| ADC/INS/MC 内部数据更新 | 20 Hz | `--rate` |
| BC 1553 命令堆栈循环间隔 | 20 ms（可由环境变量覆盖） | `mch_sim.cpp` |
| BC 向 MFD 发送导航帧 | 100 ms（10 Hz） | `--period-ms` |
| 1553 RT 响应超时 | 200 ms | `mch_sim` / `sim_bus` |

默认参数用于课程演示。MFT/MMT 精确帧周期尚未实现，不能把 20 ms 循环等同于硬件级的 1553B 消息时序。

## 7. 1553B 与 MCH API

### 7.1 字级模型

- 命令字：RT 地址（5 位）、T/R 位、子地址（5 位）、字计数（5 位，32 用 0 表示）；
- 状态字：RT 地址、消息错误、测试、服务请求、广播、忙、子系统标志、动态总线控制、终端标志；
- 奇校验：数据位加校验位总数为奇数；
- 同步位、曼彻斯特编码和电气层不在范围内。

### 7.2 MCH API 子集

初始化/通用：

- `Init_Module_MCH`
- `Release_Module_MCH`
- `Set_Mode_MCH`
- `Set_Protocol_MCH`
- `Stop_Card_MCH`
- `Get_BIT_Value_MCH`
- `Get_Error_String_MCH`

BC：

- `Set_BC_Cmd_MCH` / `Get_BC_Cmd_MCH`
- `Load_BC_Datablk_MCH` / `Read_BC_Datablk_MCH`
- `Run_BC_MCH`
- `Last_BC_Cmdnum_MCH`
- `Command_Word_MCH`
- `Control_Word_MCH`

RT：

- `Set_RT_Num_MCH`
- `Run_RT_MCH`
- `Load_Datablk_MCH` / `Read_Datablk_MCH`
- `Set_RT_Status_MCH` / `Set_Status_Clear_MCH`
- `Get_Datablk_Accessed_MCH`

中断相关：

- `Set_Interrupt_Mask_MCH`
- `Set_Subaddr_Int_MCH`
- `Wait_For_Interrupt_MCH`

当前实现是 API 兼容子集；中断接口为兼容占位，RT 访问通过轮询处理。

### 7.3 仿真引擎

`mch_sim` 提供与厂商 API 同名的函数，内部包含：

- BC 命令堆栈解释器；
- RT 数据表；
- 1553 控制字和状态字模型；
- 与 `sim_bus` 的 TCP 连接；
- 数据块/状态读写；
- 错误码和错误字符串。

`Init_Module_MCH(SIMULATE, 0)` 创建一个软件模块句柄。BC 通过命令堆栈循环轮询 3 个 RT；RT 按地址注册到 `sim_bus`，收到请求后返回当前数据。

### 7.4 真实厂商库

- 头文件：`Proto_mch.h`（以及 `Error_mch.h`、`error_devio.h`、`flags_mch.h`）；
- 库：`mchms.lib`；
- SDK 目录：`ExcCD/program files/Excalibur/M4K1553MCH Software Tools`；
- 32 位；`mchms.lib`/`mchms.dll` 是 i386 版本；`mchms.dll` 运行时依赖 `EXC4000MS.dll`，还需要 ExcCD 驱动；
- 路线 A 的 `scripts/build_vc6_vendor.bat` 已验证编译/链接路径，生成 `*_vendor.exe`；未接板卡运行。

真实模式需要：

1. 安装 ExcCD 驱动；
2. 设置真实 `MIL1553_DEVICE_NUM`/`MIL1553_MODULE_NUM`；
3. 用 BC 或 RT 模式初始化板卡；
4. BC/MFD 使用真实 COM；
5. 使用真实 1553 线缆、终端和耦合器。

## 8. RS232 导航帧

### 8.1 帧结构

现代树 [`serial_frame.hpp`](../include/mil1553/serial_frame.hpp) 定义：

| 偏移 | 长度 | 字段 | 说明 |
| --- | --- | --- | --- |
| 0 | 2 | magic | `0xA55A`，按大端写入（字节 `A5 5A`） |
| 2 | 1 | version | 1 |
| 3 | 1 | type | 1 = 正常导航快照，2 = 含失效标记 |
| 4 | 2 | sequence | 小端 u16 |
| 6 | 2 | payload_len | 小端 u16，最大 1024 |
| 8 | N | payload | 导航快照数据 |
| 8+N | 2 | crc | CRC-16/CCITT-FALSE，小端 |

CRC 覆盖 version 到 payload 末尾，不覆盖 magic 和 CRC 自身。实现使用初值 `0xFFFF`、多项式 `0x1021`。

### 8.2 导航 payload

| 偏移 | 长度 | 字段 |
| --- | --- | --- |
| 0 | 4 | 快照 sequence（u32 小端） |
| 4 | 8 | timestamp_ms（u64 小端） |
| 12 | 20 | ADC 10 words |
| 32 | 24 | INS 12 words |
| 56 | 12 | MC 6 words |

正常帧 payload 长度 = 12 + 56 = 68 字节；完整导航帧 = 8 + 68 + 2 = 78 字节。类型 2 在 payload 末尾追加一个失效掩码字节，完整帧长 79 字节。

### 8.3 解析行为

`FrameParser` 按增量字节流工作：

- 搜索 magic，丢弃前置垃圾；
- 头部未收齐时等待；
- payload 长度非法或超过 1024 时丢弃或重同步；
- 校验 CRC，坏帧被丢弃；
- 支持半包、粘包、多帧连续到达。

## 9. sim_bus 线协议

现代树 [`sim_bus.hpp`](../include/mil1553/sim_bus.hpp) 的协议头为 14 字节：

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| magic | u32 | `0x33353531`（ASCII “1553”，小端存储） |
| version | u8 | 1 |
| type | u8 | 消息类型 |
| flags | u16 | 保留 |
| request_id | u32 | 请求标识 |
| payload_len | u16 | 负载长度，最大 4096 |

消息类型：Register、RegisterAck、TransferRequest、TransferResponse、Error、Ping、Pong、Trace、NodeStatus。

路由规则：

- BC 是唯一的总线控制器；
- `sim_bus` 按 RT 地址选择目标连接；
- 未注册、断开或 200 ms 内未响应时返回 Error/超时；
- 每个请求用 `request_id` 串联日志；
- 现代树的 Monitor 只能接收 Trace/NodeStatus，不参与总线控制。

路线 A 的 `sim_bus` 只保留 Register、RegisterAck、TransferRequest、TransferResponse、Error、Ping、Pong，**去掉了 trace/monitor/NodeStatus**，因为它在 VC6 中只服务无界面节点测试。

## 10. 构建与运行模式

### 10.1 现代树

- 编译器：C++17；
- 构建：CMake + Ninja；
- 串口：TCP；
- 界面：`monitor` TUI、`mfd_node` TUI（可用 `--plain` 输出逐行日志）；
- 测试：4 个 CTest 项。

### 10.2 路线 A

- 编译器：VC++ 6.0（C++98）；
- 系统：Windows XP SP3；
- 构建：`build_vc6.bat`；
- 界面：控制台日志与五个 MFC 视图；
- 串口：TCP 或 Win32 COM；
- 测试：单元测试 + TCP/COM 冒烟。

### 10.3 构建产物

现代树：

```text
build/bin/sim_bus
build/bin/adc_node
build/bin/ins_node
build/bin/mc_node
build/bin/bc_node
build/bin/mfd_node
build/bin/monitor
build/bin/node_demo
build/bin/mil1553_tests
build/bin/mch_api_tests
```

路线 A：

```text
legacy\vc6\build\lib\mil1553_core.lib
legacy\vc6\build\bin\sim_bus.exe
legacy\vc6\build\bin\adc_node.exe
legacy\vc6\build\bin\ins_node.exe
legacy\vc6\build\bin\mc_node.exe
legacy\vc6\build\bin\bc_node.exe
legacy\vc6\build\bin\mfd_node.exe
legacy\vc6\build\bin\nav_view.exe
legacy\vc6\build\kit\run.bat
legacy\vc6\vendor\bin\*_vendor.exe
legacy\vc6\build\bin\mil1553_tests.exe
legacy\vc6\build\bin\mch_api_tests.exe
```

## 11. 测试与验证

### 11.1 已完成的测试矩阵

| 测试 | Linux 现代树 | Linux 路线 A | XP + VC6 |
| --- | --- | --- | --- |
| `mil1553_tests` | 通过 | 通过 | 通过 |
| `mch_api_tests` | 通过 | 通过 | 通过 |
| 五进程 TCP | `smoke_multiprocess` / `smoke_formal` 通过 | `smoke_formal` 通过 | `smoke_tcp.bat` 通过 |
| 五进程 COM | 不适用 | 不适用 | QEMU COM1↔COM2 通过 |
| RT 恢复 | smoke_recovery 通过 | smoke_recovery 通过 | INS 停启通过 |
| MFD 链路 | 无此用例 | mfd_link 通过 | BC 停启通过 |
| 五个 MFC 视图 | 不适用 | 不适用 | 通过 |
| 厂商 SDK 编译/链接 | 不适用 | 不适用 | 通过（4 个 `*_vendor.exe`） |

### 11.2 Windows XP 实测摘要

- 全新启动后 `build_vc6.bat` 和 `build_vc6_tests.bat` 重建通过；
- `mil1553_tests` 输出 `all mil1553 core tests passed`；
- `mch_api_tests` 输出 `all MCH API tests passed`；
- 新版 XP 实测全套启动、跳过 INS、INS 和 BC 停启、虚拟 COM 收发，见[截图与日志](course-build.md)。
- 厂商目标四个程序可独立链接。错误配置在调用模块初始化前被拒绝。新版编译日志未出现此前的警告。

### 11.3 证据

以下为历史工具链记录，新版请优先看[课程联调版](course-build.md)。
- [VC6 验证记录](evidence/vc6-verification.md)
- [VC6 日志目录](evidence/vc6-logs/)
- [MFC smoke 截图](evidence/screenshots/winxp-mfcwin.png)
- [COM BC 日志截图](evidence/screenshots/winxp-com-bc.png)
- [厂商构建截图](evidence/screenshots/winxp-vendorbuild2.png)

## 12. 当前状态

### 12.1 已完成

- 仿真核心、协议、五个进程；
- 现代 TUI/系统面板；
- 路线 A C++98 移植；
- Windows XP + VC6 实际编译和运行；
- TCP 与 COM 两条串口路径；
- 单元测试和五进程集成测试；
- 五个 MFC 视图与同机快照发布；
- 厂商 SDK 编译/链接检查；
- 项目文档、使用手册和验证证据。

### 12.2 未完成

- 课程界面验收及必要的同进程适配；
- 真实 1553 板卡运行；
- 真实 RS232 电气层和五台机器部署；
- 真实硬件上的 MFT/MMT 时序和高级 1553 功能；
- 完整故障注入、长期稳定性和性能测试；
- 现代树 VS2022 实际编译验证。

### 12.3 与课程验收的差距

- **每个软件均有 MFC 界面**：目前只有 MFC smoke；这是设计报告和演示前必须补齐的项。
- **真实硬件**：当前仿真验证完整；若老师要求真实板卡演示，还需实验室完成驱动、板卡、COM 和五机部署。
- **设计报告**：本文件、架构手册、使用手册和验证记录可作为报告素材，但仍需按课程格式补充成员分工、需求分析、详细设计图和测试结论。

## 13. 风险与待确认

1. 老师是否要求真实 1553/RS232 硬件验收，还是纯仿真演示即可。
2. 实验室板卡型号、SDK 版本和 Windows 位数；ExcCD 是 2004 年的 32 位版本。
3. 五个节点的边界是“五个独立程序”还是“一个集成程序 + 多个窗口”。
4. BC 是否必须实现 MFT/MMT 精确周期；RT 动态数据是否需要 PingPong/多缓冲。
5. RT3-MC 的职责、数据字段和是否使用 INS 位置。
6. 真实模式下日志可见性有限，是否需要增加 BM 通道。
7. 确认独立显示进程能否满足课程要求。

## 14. 下一步路线图

### 阶段 1：组员替换与复测

从组员包逐一替换节点，核对每种角色的断开、恢复与退出。自定义显示应保留源失效遮罩，不能将无效字段的占位零值显示为实测值。


### 阶段 2：真实 1553 板卡

- 安装 ExcCD 驱动；
- 用 `*_vendor.exe` 或 MFC 工程连接真实板卡；
- 在 BC + 单 RT 上验证 API 和设备号；
- 再扩展到 BC + 3 RT；
- 记录实际错误码、状态字和数据字。

### 阶段 3：真实 RS232 和部署

- 实验室 COM 口、波特率、线缆和终端；
- 五台机器部署；
- 端到端时延、丢帧和错误处理测试。

### 阶段 4：高级功能

- MFT/MMT 精确调度；
- BM、RT-to-RT、模式码、PingPong、双总线；
- 故障注入和长期稳定性测试。

## 15. 建议的 4 人分工

课程要求 4 人一组。以下为建议分工，不代表实际成员名单：

| 角色 | 工作 |
| --- | --- |
| A. 核心/BC | `mch_sim`、BC 命令堆栈、导航帧、系统集成 |
| B. RT 节点 | ADC/INS/MC 数据模型、1553 接口、RT 测试 |
| C. MFC/显示 | 五个 MFC 窗口、MFD 导航显示、与核心快照绑定 |
| D. 测试/联调/报告 | 测试脚本、验证记录、VM/真实硬件联调、设计报告 |

跨角色约定：

- 数据字段和字表变更必须同步更新 [架构设计手册](architecture.md)；
- 任何新 API 或协议变更必须补单元测试；
- MFC 与核心使用相同的 `/MD` CRT 设置；
- 所有硬件测试记录必须包含板卡型号、驱动版本、设备号和结果。

## 16. 文件组织

仓库根目录是 `1553b-sim/`。

```text
1553b-sim/
├── README.md                     # 项目入口
├── CMakeLists.txt                # 现代 C++17 构建
├── include/mil1553/              # 现代公共头文件
├── src/                          # 现代核心实现
├── apps/                         # 现代节点、sim_bus、monitor、demo
├── tests/                        # 现代单元测试
├── scripts/                      # Linux 冒烟脚本
├── docs/
│   ├── README.md                 # 文档索引
│   ├── project-overview.md       # 本文件
│   ├── user-manual.md            # 使用手册
│   ├── architecture.md           # 架构设计
│   ├── acceptance.md             # 验收检查
│   ├── mfc-integration.md        # MFC 接入
│   ├── hardware-integration.md   # 真实硬件对接
│   └── evidence/                 # 验证记录、日志、截图
└── legacy/vc6/                   # Windows XP + VC6 C++98 兼容树
    ├── README.md
    ├── include/mil1553/
    ├── src/
    ├── apps/
    ├── tests/
    ├── scripts/
    ├── build_vc6.bat
    ├── build_vc6_tests.bat
    ├── run_sim_tcp.bat
    └── run_sim_com.bat
```

仓库外的支撑文件在 `../vm/`：

- `vm/winxp.qcow2`：已安装 Windows XP SP3 + VC6 的虚拟机磁盘；
- `vm/winnt-floppy.img`：无人值守安装软盘/日志软盘；
- `vm/vc6-source.iso`、`vm/vc6-transfer.iso`：源码/VC6 传输镜像；
- `vm/vc6-verification.md`、`vm/vc6-logs/`、`vm/*.png`：原始验证记录与截图；
- `vm/README.md`：虚拟机启动和 noVNC 说明。

外部资料：

- `ExcCD/`：厂商 SDK、驱动和 Demo；
- `1553pcimch-sw(1).pdf`、`研究训练.pdf`：课程/硬件参考资料。

## 17. 参考资料

- 课程文件：`研究训练.pdf`，2026 年研究训练，题目（2）导航 MFD；
- 厂商 SDK：`ExcCD/program files/Excalibur/M4K1553MCH Software Tools`；
- 厂商 API：`Proto_mch.h`、`mchms.lib`、`mchms.dll`、`EXC4000MS.dll`；
- 项目架构：[architecture.md](architecture.md)；
- 使用步骤：[user-manual.md](user-manual.md)；
- 验收与证据：[acceptance.md](acceptance.md)、[evidence/vc6-verification.md](evidence/vc6-verification.md)。
