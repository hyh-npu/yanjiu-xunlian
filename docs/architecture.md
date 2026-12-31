# 1553B 仿真子项目架构设计手册

## 1. 目标与范围

本项目为“综合航电系统仿真”课程题目（2）——导航 MFD 画面——提供 1553B 通信仿真子项目和高带宽调试基础设施。

最终目标不是复刻 MIL-STD-1553B 的电气层，而是：

1. 在没有 1553 板卡的本机上，以**多进程**方式跑通课程要求的数据链。
2. 节点程序保持独立进程，不通过共享内存绕过通信，仿真时用 `sim_bus` 替代物理总线。
3. 节点业务代码与 Excalibur PCI/MCH 板卡 API 对齐，真实硬件模式能够改用厂商 SDK 和真实 COM。
4. Windows XP 的显示进程从同机共享内存读取快照，Linux 用 TUI 和日志调试。

一期只覆盖课程必需项：

- BC 轮询 RT1（ADC）、RT2（INS）、RT3（MC）；
- RT 数据动态变化；
- BC 经 RS232 字节流向 MFD 发送导航数据；
- 全部节点各有独立进程和可替换的显示壳；
- 详细日志和寄存器/字级调试信息。

一期明确不做：BM 总线监听、RT-to-RT、模式码全量支持、双总线、广播、完整重试、1553A、PingPong/多缓冲、硬件中断日志全量采样。以上作为后续扩展。

## 2. 课程要求对应关系

| 课程要求 | 本设计对应 |
| --- | --- |
| 每个软件均有 MFC 界面 | 五个通信进程分别配套一个 nav_view 显示进程 |
| 仿真各 RT 数据动态变化 | ADC/INS/MC 节点内部传感器模型按场景推进 |
| MFD 完成动态显示 | MFD 进程接收 RS232 帧并输出导航快照，前端壳显示 |
| BC 完成数据通信调度 | BC 节点构造并运行 1553 命令堆栈，周期轮询三个 RT |
| 1553B 通信 | BC 与 RT 经虚拟 1553 总线交换命令/状态/数据字 |
| RS232 通信 | BC↔MFD 使用字节流；仿真用 TCP，真实环境用 Win32 COM |
| VC++ 开发 | XP 交付采用 VC6/C++98 和 MFC；现代树采用 C++17 |
| 设计报告与演示 | 架构文档、协议日志、测试记录和 TUI/MFC 演示 |

## 3. 运行形态

### XP 显示路径

节点 → [Panel](../legacy/vc6/include/mil1553/display.hpp) → 同角色 [nav_view](../legacy/vc6/apps/nav_view.cpp)。名称按角色区分，同机每角色只允许一个写入者。共享内容为 NavSnapshot、失效掩码、更新时间及 PID。互斥量不可用时跳过本轮，窗口每 100 ms 刷新，数据超过 500 ms 未更新时隐藏读数。不同机器用各自本地的发布者。共享快照不能替代跨机通信协议。

同一台机器默认共 11 个进程，即 5 个业务节点、1 个 sim_bus、5 个显示进程。关闭显示不停止节点。厂商模式不启动 sim_bus。

### 3.1 仿真模式

```
BC.exe ──1553B──┐
ADC.exe (RT1) ──┤
INS.exe (RT2) ──┼── sim_bus.exe
MC.exe  (RT3) ──┘
BC.exe ──RS232/TCP 字节流── MFD.exe
```

- 五个节点各是一个独立可执行程序。
- `sim_bus` 是仿真专用进程，只负责把 BC 命令路由到对应 RT 进程并返回响应。
- 真实模式下**没有** `sim_bus`。
- RS232 是点对点链路，仿真时 BC 与 MFD 直接建立 TCP 连接，不经过 `sim_bus`。

### 3.2 真实模式

- BC PC：本机 1553 板卡（BC 模式）+ 本机 COM 口。
- ADC/INS/MC PC：各自本机 1553 板卡（RT 模式），RT 地址分别为 1/2/3。
- MFD PC：本机 COM 口，不接 1553。
- 物理 1553 总线连接四块板卡；BC 与 MFD 之间用真实 RS232 线缆。
- 节点程序不启动 `sim_bus`，通过厂商 API 和 COM 访问硬件。

### 3.3 端口与地址（默认值，可配置）

- `sim_bus` 默认监听 `127.0.0.1:55553`，可通过命令行或配置文件修改。
- BC 的串口仿真默认监听/连接端口由配置文件指定；不硬编码。
- 真实 COM 口号、波特率、数据位、校验、停止位都放入配置。

## 4. 节点与数据契约草案

数据契约是**项目内部草案**，需要在实现前冻结。课程 PDF 只规定角色和画面，没有规定数据字表。

| 节点 | 进程角色 | 输出字段 | 1553 映射（草案） |
| --- | --- | --- | --- |
| ADC | RT1 大气数据计算机 | 攻角、侧滑角、马赫数、真空速、气压高度 | RT 地址 1，子地址 1，RT→BC，5 个浮点数 = 10 words |
| INS | RT2 惯导 | 俯仰、横滚、航向、速度、经度、纬度 | RT 地址 2，子地址 1，RT→BC，6 个浮点数 = 12 words |
| MC | RT3 任务计算机 | 航路点、状态、距离、方位 | RT 地址 3，子地址 1，RT→BC，6 words |
| BC | 总线控制器 | 调度状态、总线日志、送往 MFD 的导航帧 | 命令堆栈；BC 数据块 0/1/2 |
| MFD | 导航显示 | 最新导航快照 | 只接 RS232，不接 1553 |
| sim_bus | 仿真总线服务 | 注册表、传输 trace、错误统计 | 仅仿真模式 |

### 4.1 浮点打包

- 每个 32 位 IEEE-754 浮点数拆成两个 16 位 word。
- 约定高 16 位在前、低 16 位在后。
- 具体实现见 `include/mil1553/data.hpp`。
- 1553 命令/状态字按 MIL-STD-1553B 位定义，状态字保留位写 0。

### 4.2 一期调度

- BC 通过命令堆栈循环轮询 RT1/RT2/RT3。
- 一期采用连续循环 + 可选帧间隔的方式，先保证功能；MFT/MMT 精确调度在后续对照厂商 Demo 验证后接入。
- 建议 MFD 输出帧率 10Hz，节点内部数据模型 20Hz，均可配置。
- 一期 MC 独立生成航路数据，不从 INS 接收位置；如果课程后续要求 MC 使用 INS 位置，则增加 BC→RT 写入数据块。

## 5. MCH API 对齐原则

实际硬件为 Excalibur EXC-1553PCI/MCH（或 M4K1553MCH）。工作区 `ExcCD/program files/Excalibur/M4K1553MCH Software Tools` 是对应 SDK；`1553PCMCH Software Tools` 是旧 PC/MCH（ISA）产品，不能混用。

### 5.1 必须复刻的模型

- BC：`CMDENTRY` 命令堆栈 + 数据块 + 硬件执行的调度。
- RT：子地址数据表，板卡自动应答。
- RT 读取数据时前两个字是 Message Information 和 Time-Tag，之后才是数据。
- 相同调用顺序、相同句柄语义、相同错误返回码。
- 定时单位沿用厂商定义：MFT 为 64µs 计数单位，MMT 为 24MHz 时钟单位；仿真加速只能缩放时钟，不能改参数含义。

### 5.2 一期 API 子集

初始化/通用：

- `Init_Module_MCH`
- `Release_Module_MCH`
- `Set_Mode_MCH`
- `Set_Protocol_MCH`
- `Stop_Card_MCH`

BC：

- `Set_BC_Cmd_MCH`
- `Get_BC_Cmd_MCH`
- `Load_BC_Datablk_MCH`
- `Read_BC_Datablk_MCH`
- `Run_BC_MCH`
- `Last_BC_Cmdnum_MCH`
- `Command_Word_MCH`
- `Control_Word_MCH`

RT：

- `Set_RT_Num_MCH`
- `Run_RT_MCH`
- `Load_Datablk_MCH`
- `Read_Datablk_MCH`
- `Set_RT_Status_MCH`
- `Set_Status_Clear_MCH`
- `Get_Datablk_Accessed_MCH`

中断（后续扩展）：

- `Set_Interrupt_Mask_MCH`
- `Set_Subaddr_Interrupt_MCH`
- `Wait_For_Interrupt_MCH`
- `Get_Pending_Value_MCH`

### 5.3 实现边界

- 仿真构建提供与上述函数同名的实现（`mch_sim`）；真实构建链接厂商 `mchms.lib`。
- 不允许节点业务层直接发 TCP 来绕过 MCH API。
- 仿真模式中 `sim_bus` 只负责虚拟总线；BC 命令堆栈由 `mch_sim` 中的 BC 引擎解释。
- 未实现的 API 必须返回明确错误并记录日志，不能静默成功。
- 厂商 SDK 是 32 位 i386 版本；如最终使用这套 SDK，Windows 构建应统一为 Win32/x86。若实验室要求 x64，必须向厂商索取支持 x64 的新工具包。

## 6. sim_bus 线协议

一期使用便于调试的二进制消息，统一小端字节序。

### 6.1 消息头

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| magic | u32 | `0x33353531`（ASCII "1553" 按小端存储） |
| version | u8 | 当前为 1 |
| type | u8 | 消息类型 |
| flags | u16 | 保留，0 |
| request_id | u32 | 请求标识 |
| payload_len | u16 | 后随负载长度 |
| payload | bytes | 按类型解释 |

消息类型：

- `Register`：节点注册（BC 或 RT，RT 地址）。
- `RegisterAck`：注册结果。
- `TransferRequest`：一次 1553 传输请求（RT 地址、子地址、方向、字数、命令字、可选数据字）。
- `TransferResponse`：RT 返回的状态字和可选数据字。
- `Error`：注册失败、目标未注册、超时等。
- `Ping/Pong`：连通性检查。
- `Trace`：仅发给 Monitor 角色，包含一次传输的 RT/SA/方向/字数字/状态/耗时/数据摘要。

角色包括 BC、RT、被动 Monitor 和 Node。Monitor 只接收 trace/状态，不参与 1553 总线控制；Node 用于 BC/MFD 向面板上报运行状态（`NodeStatus`，非 1553 总线流量）。

### 6.2 路由规则

- BC 唯一发起传输。
- `sim_bus` 按 RT 地址选择目标连接；未注册或断开时返回错误/超时。
- 同一时间只处理一个请求；仿真一期不模拟微秒级总线时序。
- 每个请求携带 `request_id`，日志用该 ID 串联 BC 请求、RT 响应与 MFD 接收。

### 6.3 超时

- 默认 RT 响应超时 200ms，可在配置中改。
- 仿真故障注入可以模拟超时、节点离线、状态错误和字错误。

## 7. 节点业务

### 7.1 ADC / INS / MC

- 每个进程内部有独立的数据模型和场景参数。
- 节点不能读取其他节点内存；跨节点数据只能经 1553 或 MFD 串口。
- 数据更新与 BC 查询解耦，RT 数据表只保存当前值。
- 节点日志记录本地数据快照、API 状态、最近访问的 RT/SA 信息。

### 7.2 BC

- BC 负责构造命令堆栈、读取 RT 数据块、按 10Hz 组装导航快照，并通过串口发送。
- 应用层不逐条调用“发送一次 1553 消息”，而是通过 `Run_BC_MCH` 启动已配置的命令堆栈。
- BC 通过读数据块获得 RT 数据；一期不做 BC→RT 数据写入。
- BC 的串口发送逻辑与 1553 调度解耦，便于独立测试。

### 7.3 MFD

- MFD 只接收 RS232 字节流，不参与 1553。
- 帧解析器必须支持半包、粘包、CRC 错、丢弃坏帧。
- NavSnapshot 包含序号、时间戳与数据。源失效掩码由降级帧和 PanelData 单独携带。

## 8. RS232

- 仿真：TCP 原始字节流；RS232 帧解析器与真实 COM 共用。
- 真实：Win32 COM，配置波特率/数据位/停止位/校验/超时。
- 本地验证：com0com 虚拟串口对，或 QEMU 的两个 16550 串口 + 主机 PTY 中继；`legacy/vc6` 已用 QEMU 的 COM1↔COM2 实测 `Win32SerialPort`。
- 题目要求 BC-MFD 使用 RS232；最终演示必须保留真实 COM 路径。
- 默认 115200、8N1、无流控。正常帧 78 字节，降级帧 79 字节，详见[数据契约](project-overview.md)。
- XP 兼容版按 50 ms 轮询，连续约 500 ms 无合法新帧报告失联。重复上一帧序号和 CRC 错误不刷新计时。新 TCP 连接清空解析缓存，不能拼接上一个连接的残帧。

## 9. 日志与 TUI

- 日志事件字段：`sim_time`、`wall_time`、`host`、`pid`、`role`、`mode`、`level`、`category`、`trace_id`、`message` 和结构化细节。
- 业务线程只入队，文件写入与 TUI 显示由独立线程消费；队列满时优先丢 TRACE/DEBUG 并计数，不能阻塞 BC 调度。
- TUI 不直接读取核心内部变量，只消费 NodeRuntime 快照和日志环形缓存。
- TUI 页面：节点态、1553 传输、RS232 帧、日志过滤、故障注入。
- 仿真可记录每个 1553 传输；真实硬件模式只能记录 API 可见事件（BC 命令堆栈状态、RT 子地址中断/Block Accessed），完整 trace 需要 BM 或额外通道。
- 最终 MFC 前端读取同一个快照接口，不依赖 TUI。

## 10. 并发与平台

- 运行时多线程模式：每个节点有数据更新线程、接收/发送线程和 UI 线程；核心节点逻辑不直接 `sleep` 控制调度。
- 测试模式：单进程内可注入时钟，用于确定性单元测试；正式运行仍是多进程。
- 网络：Windows 用 Winsock2，Linux 用 POSIX socket；封装在公共 TCP 层，不把平台 API 散落到节点代码。
- 文件路径使用 `std::filesystem`，线程使用 `std::thread`。
- Windows 交付按 VC6、Win32 x86、/MD 编译。厂商目标使用独立的 vendor 输出目录。
- Linux 构建主要用于当前开发机的协议、网络和单元测试；Windows XP + VC6 的实际编译/运行验证已另外完成，但不能替代真实 1553 板卡和正式 MFC 界面验收。

## 11. 代码结构

```
1553b-sim/
├── CMakeLists.txt
├── docs/
│   ├── README.md                 # 文档索引
│   ├── project-overview.md       # 项目级总览
│   ├── user-manual.md            # 使用手册
│   ├── architecture.md
│   ├── acceptance.md
│   ├── mfc-integration.md
│   ├── hardware-integration.md
│   └── evidence/                 # VC6/XP 验证记录与日志
├── include/mil1553/
│   ├── words.hpp          # 1553 命令/状态/数据字
│   ├── data.hpp           # ADC/INS/MC 数据与字打包
│   ├── serial_frame.hpp   # RS232 帧编解码
│   ├── serial_port.hpp    # 串口字节流抽象（TCP 仿真）
│   ├── tcp.hpp            # 跨平台阻塞 TCP
│   ├── sim_bus.hpp        # sim_bus 消息/客户端/监视器
│   ├── mch_api.hpp        # 厂商 MCH API 兼容声明
│   └── app_support.hpp    # 环境变量/参数辅助
├── src/
│   ├── words.cpp
│   ├── data.cpp
│   ├── serial_frame.cpp
│   ├── serial_port.cpp
│   ├── tcp.cpp
│   ├── sim_bus.cpp
│   ├── mch_sim.cpp        # BC/RT 仿真引擎 + MCH API
│   └── app_support.cpp
├── apps/
│   ├── sim_bus_main.cpp
│   ├── adc_node_main.cpp
│   ├── ins_node_main.cpp
│   ├── mc_node_main.cpp
│   ├── bc_node_main.cpp
│   ├── mfd_node_main.cpp
│   ├── monitor_main.cpp
│   ├── node_demo_main.cpp # 传输层冒烟
│   └── rt_sensor_common.hpp
├── scripts/
│   ├── smoke_multiprocess.sh
│   └── smoke_formal.sh
├── tests/
│   ├── test_core.cpp
│   └── test_mch.cpp
└── legacy/vc6/                    # Windows XP + VC6 C++98 兼容树
    ├── include/mil1553/
    ├── src/
    ├── apps/
    ├── tests/
    ├── scripts/
    └── build_vc6*.bat
```

已实现 MCH 引擎在 `src/mch_sim.cpp` 内；后续若需拆出独立 `bc_engine/rt_engine`，保持接口不变即可。

## 12. 实施阶段

### 阶段 0：契约与骨架（已完成）

- 建目录、CMake、架构手册；
- 实现 1553 字、数据打包、RS232 帧、TCP 与 `sim_bus` 最小传输；
- 单元测试覆盖字编解码、整包/分片帧解析、CRC。

### 阶段 1：MCH API 仿真（已完成）

- 根据 ExcCD 的 `Proto_mch.h` 实现 API 子集；
- BC 命令堆栈引擎、RT 数据表自动应答；
- API 契约测试；真实板卡对照仍为外部项。

### 阶段 2：五节点闭环（已完成仿真版）

- ADC/INS/MC/BC/MFD 独立程序；
- 数据模型、命令堆栈、串口帧、本地 TUI/日志；
- 多进程集成测试；
- 总线监视 TUI。

### 阶段 3：故障与验收（已完成当前环境可做部分）

- 已有基础超时/串口 CRC 校验/解析重同步；
- 已完成 Windows XP + VC6 构建、单元测试、五进程 TCP/COM、MFC 工具链 smoke、厂商 SDK 编译链接检查；
- 已验证五窗口和 INS、BC 恢复。待做真实板卡、物理串口、长稳和演示验收。

### 阶段 4：真实硬件

- 链接 `mchms.lib` 和真实驱动；
- BC+单 RT 实测；
- 全节点和真实 COM 联调。

## 13. 风险与待确认

1. 老师是否要求真实 1553/RS232 板卡，还是纯仿真可验收。
2. 实验室实际板型、SDK 版本、Windows 位数；ExcCD 是 2004 年 32 位版本。
3. BC 调度是否需要 MFT 精确帧周期、RT 动态数据是否需要 PingPong/多缓冲。
4. RT3-MC 的职责、数据字段和是否接收 INS 位置。
5. 确认课程是否允许通信与显示分进程运行。
6. 真实模式日志受 API 可见性限制；是否允许增加 BM 通道。
