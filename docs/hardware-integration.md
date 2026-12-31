# 真实硬件对接与硬件测试计划

> 最新可运行版本见 [XP 组员版与验证结果](course-build.md)。下文的历史状态和待办以该记录为准。

> 本期交付以 [XP 与 Excalibur 整体方案](xp-delivery.md) 为准。现场使用[联调记录模板](lab-run-template.md)。

## 1. 当前状态

实验室采用 legacy/vc6 的 XP x86 版本。Win32SerialPort 已经实现；历史记录包含虚拟串口收发和厂商链接。新版仍需验证真机配置、BC 数据有效性和板卡调度。禁止把厂商 DLL 的 SIMULATE 当作软件后端，[无板卡试验](../legacy/vc6/probe/README.md) 在设置模式时出现访问冲突。

## 2. 硬件和软件准备

### 2.1 硬件

题目（2）按每节点独立部署：

| 节点 | 1553 接口 | RS232 |
| --- | --- | --- |
| BC | 1 块支持 BC 模式的 1553 接口 | 1 个本地 COM 口 |
| ADC / RT1 | 1 块 1553 RT 接口，RT 地址 1 | 无 |
| INS / RT2 | 1 块 1553 RT 接口，RT 地址 2 | 无 |
| MC / RT3 | 1 块 1553 RT 接口，RT 地址 3 | 无 |
| MFD | 无 | 1 个本地 COM 口 |

需要：4 个 1553 接口、2 个 COM 口、1553 总线缆/耦合器/终端、RS232 交叉线或直连线（按 DTE/DCE 和实验室接线确认）。

### 2.2 软件

- Windows XP x86、VC++ 6.0 和 MFC。
- ExcCD 中 `M4K1553MCH Software Tools` 的 SDK：`Proto_mch.h`、`mchms.lib`、`mchms.dll`、`EXC4000MS.dll`、驱动和 Demo。`mchms.dll` 运行时依赖 `EXC4000MS.dll`，运行前必须完整安装驱动，不能只复制 `mchms.dll`。
- `ExcConfig` 配置驱动和板卡设备号。
- 如果使用 ExcCD 的 2004 年版本，按 Win32/x86 构建；其 DLL、Demo 和驱动均为 32 位。现代 64 位 Windows 能否安装该驱动必须先确认，不行就向厂商要当前 x64 工具包。

## 3. 从仿真切到真实 1553

### 3.1 构建切换

真实构建需要：

- 定义 `MIL1553_USE_VENDOR_MCH`，让 `mil1553/mch_api.hpp` 包含厂商 `proto_mch.h`；
- 不链接 `mch_sim`，避免与厂商函数符号冲突；
- 把 `mchms.lib` 加入链接，把厂商头文件和库目录加入 include/link path；
- 保持 `MIL1553_DEVICE_NUM`/`MIL1553_MODULE_NUM` 与 ExcConfig 中的值一致；
- 仍按 Win32/x86 生成程序（使用 ExcCD 时）。

当前 CMake 还没有提供这个切换开关，需要在构建脚本/工程中增加，或者由前端组员在 VS 工程中直接配置。上板前需核实模块参数、命令堆栈定时和命令完成状态。

### 3.2 设备号和端口

- 仅限自研 mch_sim 仿真：`MIL1553_DEVICE_NUM=65535`（`SIMULATE`）。
- 真实模式要求显式设置 MIL1553_DEVICE_NUM 和 MIL1553_MODULE_NUM。前者只接受十进制 0–65534，后者为 0–3。通过格式检查不代表板卡存在，必须以本机 ExcConfig 和厂商示例核实。
- RT 地址由 `Set_RT_Num_MCH` 设置：ADC=1、INS=2、MC=3。
- 每个真实节点只运行自己的进程，不能启动 `sim_bus`。

### 3.3 串口替换

- BC 使用本机 COM 打开发往 MFD 的串口；
- MFD 使用本机 COM 打开接收 BC 的串口；
- 复用 `encode_serial_frame`/`FrameParser` 和 `NavSnapshot` 载荷；
- VC6 版使用已有的 `Win32SerialPort`，传入 `--serial-mode com` 和实际端口；
- 当前发送端和接收端的 TCP 端口配置在真实模式不再使用。

真实 COM 参数（波特率、数据位、校验、停止位、流控）必须和实验室接线一致；题目 PDF 未给出这些参数。

## 4. 上真机顺序

### 阶段 0：驱动和板卡自检

1. 安装 ExcCD 驱动，配置 ExcConfig。
2. 运行厂商 `Demo_BC`、`Demo_Rt`，必要时接回环电缆。
3. 用 `Get_BIT_Value_MCH` 和 Demo 确认板卡、BC/RT 模式、驱动和 DLL 均正常。

此阶段先让厂商 Demo 跑通，不要先跑我们的程序；否则无法区分问题在驱动还是节点代码。

### 阶段 1：单板/已知数据测试

- 用厂商 Demo 或一个最小 BC 程序发 3 字查询，RT 返回固定字（如 `AAAA BBBB CCCC`）。
- 验证命令字、状态字、数据字和超出字数错误。
- 若有回环/仿真模式，先做单板自检。

### 阶段 2：BC + 单 RT 真机

- 两台机器：BC PC 和 ADC（或 INS）PC；
- 接真实 1553 总线并设好地址；
- 发送 10/12 words 查询，检查 BC 数据块、状态字、超时；
- 比较仿真 trace 和硬件日志中相同请求的字段。

### 阶段 3：三 RT 和 BC 调度

- 接入 ADC/INS/MC 三台真实节点；
- 验证 BC 命令堆栈依次轮询 RT1/RT2/RT3；
- 验证 RT 数据动态更新、BC 读到新值、超时/错误为 0（正常场景）。

### 阶段 4：真实 RS232

- BC/MFD 改用真实 COM，接前先确认 DTE/DCE 和交叉/直连；
- 验证帧头、长度、序号、CRC、连续帧和 MFD 显示；
- 可用串口监听/逻辑分析仪抓字节，但要注意不要破坏通信。

### 阶段 5：五节点全链路

- BC+ADC+INS+MC+MFD 五个独立程序分布在真实节点；
- 记录启动顺序、配置、日志和状态；
- 与仿真模式同一场景对比：传输顺序、字段、状态字、帧序号、报文长度。

### 阶段 6：故障和压力

- 断开一个 RT，确认 BC 超时/错误日志和 MFD 数据策略；
- 噪声/错误注入或拔掉总线，确认不崩溃；
- 断开 COM，确认 BC/MFD 重连或报错行为；
- 连续运行，检查丢失、错位、CRC 错误和内存增长。

## 5. 用真实硬件验证仿真器

目标不是只让硬件“能跑”，还要证明仿真器没有改变协议语义。

### 5.1 独立对端

用实验室的 MerlinMCH 或厂商 BC/RT Demo 充当独立一端的 BC/RT，另一端运行我们的节点程序。这样可避免两个自研节点互相迁就：

- MerlinMCH 当 BC，验证我们的 ADC/INS/MC RT；
- MerlinMCH 当 RT，验证我们的 BC；
- 若实验室有 BM/总线分析通道，用它抓真实总线记录。

### 5.2 黄金向量

建议增加“固定测试数据”模式，使 RT 返回一组已知 word（而不是只依赖当前时间函数），在仿真和真实硬件上分别运行：

- 相同命令字 → 相同状态字；
- 相同数据块 → 相同返回字；
- 相同 BC 命令堆栈 → 相同命令顺序；
- 相同 RS232 帧字段 → 相同 CRC/长度。

当前节点的数据是 `sin(t)` 模型，不能逐字精确对比。做验收对比时需要固定数据模式或录制/回放数据。该模式尚未实现。

### 5.3 对账内容

| 项目 | 仿真 | 真机 | 判据 |
| --- | --- | --- | --- |
| 命令字 | 记录 | BC 日志/抓包 | 位字段一致 |
| 状态字 | 记录 | RT 日志/BC 状态 | RT 地址和错误位一致 |
| 数据字/字数 | 记录 | 数据块/抓包 | 顺序、字数、浮点打包一致 |
| 调度顺序 | monitor trace | BM 或 BC 记录 | 槽位顺序一致 |
| RS232 帧 | 帧日志/监听 | COM 抓包/MFD 解析 | 头、长度、序号、CRC 一致 |
| 错误处理 | 注入 | 断线/超时 | 日志和恢复行为符合设计 |

### 5.4 已知限制

- 仿真 `sim_bus` 只模拟逻辑总线和消息级时序，不模拟 Manchester 编码、电气层和微秒级响应；
- 仿真能记录每次传输；真实模式完整 trace 取决于是否使用 BM 或额外监测通道；
- 真实 `Get_Datablk_Accessed`/中断日志与仿真日志的粒度不同；
- 如果实验室只提供旧 32 位驱动，目标机/位数会限制 MFC 和 Windows 版本。

## 6. 当前构建与未验项目

[独立脚本](../legacy/vc6/scripts/build_vc6_vendor.bat) 从源文件生成 vendor 下的 obj、lib、bin，不依赖已编译的仿真库。MFD 和 nav_view 复用 XP 版程序。[硬件候选包](https://github.com/hyh-npu/yanjiu-xunlian/releases/download/v0.1.0/vendor-xp.zip) 不含驱动和厂商 DLL。厂商模式不使用运行包的 run.bat 或 stop.bat。

- 已验证四节点链接及[非法配置拒绝](../artifacts/vendor-xp/make.log)。[原生 SIMULATE 测试](../legacy/vc6/probe/README.md) 在模式切换时出现访问冲突，不能代替软件仿真。
- Read_BC_Datablk_MCH 成功只表明读出 RAM。现场需对照命令完成、应答错误和新旧数据，验证失效与恢复。软件后端的检测结果不能替代真实板卡实测。
- 待补固定输入对照、MFT/MMT 周期测量、物理串口联调及持续运行记录。
