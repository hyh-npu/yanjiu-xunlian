# MFC 前端接入说明

> 最新可运行版本见 [XP 组员版与验证结果](course-build.md)。下文的历史状态和待办以该记录为准。

> 本期交付以 [XP 与 Excalibur 整体方案](xp-delivery.md) 为准。现场使用[联调记录模板](lab-run-template.md)。

XP 版本已提供 ADC、INS、MC、BC、MFD 五个 MFC 参考视图。默认方案让 nav_view.exe 读取通信进程的本地共享快照；下文为需要把业务嵌入自有窗口的组员提供另一种接入方式。若只改绘图，不需要修改总线、串口或启动第二个同角色通信节点。

## 1. 运行边界

- 五个节点仍然是五个独立进程：ADC、INS、MC、BC、MFD。
- TUI/控制台程序只是参考壳，不应被 MFC 程序当作库去调用。
- MFC 程序应直接链接 `mil1553_core`，或者复用当前节点源码的数据生成和 MCH API 调用部分。
- `sim_bus` 是仿真专用进程；真实模式不启动它。

## 2. Windows 构建配置

- 实验室使用 XP x86、VC++ 6.0、MFC，按 legacy/vc6 的 C++98 设置编译。
- 如果使用 `ExcCD` 的 SDK，最终目标按 **Win32/x86** 构建。`mchms.lib`/`mchms.dll` 和驱动均为 32 位。
- 仿真模式链接本仓库的 `mch_sim`；真实模式链接厂商 `mchms.lib`，并在包含 `mil1553/mch_api.hpp` 前定义：

```cpp
#define MIL1553_USE_VENDOR_MCH
```

> 真实模式还需要把厂商 SDK 的头文件目录和库路径加入工程。`legacy/vc6` 已经提供 `Win32SerialPort`（真实 COM 路径）和 `scripts/build_vc6_vendor.bat`；后者已在 VC6 中用厂商 `Proto_mch.h`/`mchms.lib` 完成 4 个节点的编译/链接检查（尚未上板运行）。现代 C++17 树仍只有 TCP 串口仿真。

## 3. 设备号

- 仅限自研仿真库：`MIL1553_DEVICE_NUM` 默认 `SIMULATE`（65535）。
- 真实模式：设置 `MIL1553_DEVICE_NUM`、`MIL1553_MODULE_NUM` 为 ExcConfig 中的设备号/模块号。
- 节点代码调用 `Init_Module_MCH(device, module)`，不把设备号写死。

## 4. ADC / INS / MC 的 MFC 接法

以 ADC 为例：

1. `Init_Module_MCH`；
2. `Set_Mode_MCH(handle, RT_MODE_MCH)`；
3. `Set_Protocol_MCH(handle, MIL_STD_1553B)`；
4. `Set_RT_Num_MCH(handle, 1)`；
5. 构造 32 个 16 位 word 的数据块；
6. 定时器或工作线程更新数据并调用 `Load_Datablk_MCH(handle, 1, 0, data)`；
7. 调用 `Run_RT_MCH(handle)`。

数据映射：

- ADC RT1：子地址 1，10 words，字段 `AdcData`；
- INS RT2：子地址 1，12 words，字段 `InsData`；
- MC RT3：子地址 1，6 words，字段 `McData`。

`Load_Datablk_MCH` 按厂商接口读取 32 个 word；前 10/12/6 个 word 是有效数据，其余填 0。

## 5. BC 的 MFC 接法

1. `Init_Module_MCH`；
2. `Set_Mode_MCH(handle, BC_MODE_MCH)`；
3. `Set_Protocol_MCH(handle, MIL_STD_1553B)`；
4. 用 `Command_Word_MCH` 生成 RT1/RT2/RT3 的查询命令字；
5. 用 `Set_BC_Cmd_MCH` 写入三个 `SENDMSG` 条目和一个 `GOTO` 条目；
6. `Run_BC_MCH`；
7. 工作线程参考 bc_node_main.cpp 的 read_source，仿真用 Read_Nav_Block_Sim。厂商读块返回成功仅表示读取 RAM，需另验最近命令完成及响应状态；
8. 每 100ms 组一帧 `NavSnapshot` 并经串口发给 MFD。

UI 线程不要直接等待 1553/串口 I/O；建议使用工作线程或 MFC 定时器读取快照。

## 6. MFD 的 MFC 接法

- 接收 RS232 字节流；
- 用 `FrameParser` 处理半包/粘包/CRC 错误；
- 用 `decode_nav_payload` 得到 `NavSnapshot`；
- 通过 MFC 自绘/控件显示数据。

XP 参考实现见 [MFD 节点](../legacy/vc6/apps/mfd_node_main.cpp) 和 [MFC 绘图](../legacy/vc6/apps/nav_view.cpp)。

## 6.1 VC6/XP 兼容版

运行包使用 nav_view.exe 加角色名打开视图。只改绘图时保留原通信进程。VC6 新工程可使用组员包 sdk/include 和 sdk/mil1553_core.lib，保持 /MD 并链接 ws2_32.lib。该静态库仅用于仿真。

## 7. 已知接入缺口

- 真实 1553 厂商库的 VC6 编译/链接检查已完成（`scripts/build_vc6_vendor.bat`），但尚未上板运行；`legacy/vc6` 的 `Win32SerialPort` 已提供 COM 路径并在 QEMU 虚拟串口上实测；
- BC 精确 MFT/MMT 时序未实现；
- 如需同进程 MFC 工程，仍需集成工作线程与退出流程；
- 真实板卡和 32 位驱动需在实验室目标机验证。

<a id="rt-recovery"></a>
## RT 掉线与恢复

软件仿真中，首次成功应答前、传输失败、应答字数或 RT 地址不符、消息错误位为 1 时，对应数据源失效。该 RT 下一次正确应答后恢复。BC 为每个数据块同步读取状态和数据。此检查不能识别持续应答但传感器值冻结的情况，也不能检测整个 BC 停发。厂商库构建只检查读取函数返回值，尚未验证真实板卡的状态语义。

- 类型 1 保留原 68 字节导航载荷，所有源有效。
- 类型 2 使用 69 字节载荷。最后一字节参与 CRC，取值 1–7，位 0、1、2 分别表示 ADC、INS、MC 无效，可组合。失效字段填零，界面应隐藏对应读数，禁止把零当作实测值。
- 先用串口解析器校验帧，再按类型检查长度。类型 2 取出末字节后将前 68 字节交给 decode_nav_payload。把掩码与快照一起传递到 UI 线程，INS 无效时同时隐藏航向、姿态和位置。
- 旧版 MFD 会跳过类型 2，可能停留在上一帧。请成对升级 BC 和 MFD。帧头序号取快照序号低 16 位。

Linux 在各版本构建目录执行 `ctest -R smoke_recovery -V` 可复现全源缺失、上线、逐一掉线、逐一恢复。
