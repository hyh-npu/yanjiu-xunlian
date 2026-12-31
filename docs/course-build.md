# 课程联调版 · 2026-12-16

## 组员入口

下载 [XP 仿真运行包](https://github.com/hyh-npu/yanjiu-xunlian/releases/download/v0.1.0/course-xp.zip)，完整解压至本机可写路径（建议 C:\NavKit）。XP SP3 x86 需有 WMI、WSH、netstat、MSVCP60、MSVCRT 和 MFC42。无需厂商 SDK 或板卡。双击 run.bat 启动；stop.bat 结束本轮脚本启动的仿真进程。看 [操作说明](../legacy/vc6/kit/README_zh.txt)。不要在压缩包内启动。实验使用的是装有 VC6 的 XP，精简版 XP 需先核对运行库。

五个控制台节点负责业务与通信，外加 sim_bus。nav_view.exe 按 ADC、INS、MC、BC、MFD 各开一个独立 MFC 进程。显示窗口关闭不停止通信。640×480 时左侧窗口层叠，点击标题栏切换。MFD 的青色箭头表示相对航路点方位，黄色标记为机头方向，航向朝上。仪表直接读取节点发布的数据，没有独立生成演示值。

- 只改画面时，编辑 [nav_view.cpp](../legacy/vc6/apps/nav_view.cpp) 和 [nav_dial.h](../legacy/vc6/apps/nav_dial.h)。在同机关闭对应旧显示，单独运行新程序，例如 nav_view.exe INS。
- 替换整个节点时，先停止上一轮，再运行 run.bat ins 等跳过该节点。自有程序承担同样的通信职责。替换 MFD 时先监听再启动其他节点。不要在同机运行两个同角色数据发布者。
- [display.hpp](../legacy/vc6/include/mil1553/display.hpp) 仅适用于同机同编译布局的最新值显示。命名互斥量零等待，繁忙就跳过本次刷新。通信仍使用 TCP / COM / 厂商库。LIVE 表示本地窗口收到新快照，不能证明物理总线正常。失效源以掩码隐藏。超过 500 ms 未更新显示 NO DATA，此时应先查整条链路，再判断单个传感器。默认 BC 每 100 ms 发帧。
- 重建时在 legacy/vc6 依次执行 build_vc6.bat、build_vc6_tests.bat、scripts\package_kit.bat。输出在 build\kit。Linux 兼容版使用 CMake，Python 3 可用时另跑 mfd_link 测试。现代 C++17 版没有同步新增的 XP 界面与停发功能。

## 实测记录

| 场景 | 结果 |
|---|---|
| XP SP3 + VC6 构建、两项单测 | [通过](../artifacts/course-xp/evidence/make.log)，本次构建日志没有编译或链接警告 |
| 五个 MFC 视图与控制台 | [全套启动](../artifacts/course-xp/evidence/live.png)、[跳过 INS](../artifacts/course-xp/evidence/skip-ins.png)、[停止](../artifacts/course-xp/evidence/stop.log) |
| XP 主动结束并重启进程 | [INS 中断](../artifacts/course-xp/evidence/ins-out.png) → [恢复](../artifacts/course-xp/evidence/ins-back.png)，[BC 中断](../artifacts/course-xp/evidence/bc-out.png) → [恢复](../artifacts/course-xp/evidence/bc-back.png) |
| XP 虚拟串口 | QEMU COM1、COM2 经主机 PTY 中继，[首轮](../artifacts/course-xp/evidence/com.png)和[后续画面](../artifacts/course-xp/evidence/com-later.png)均显示实时值 |
| Linux 自动化回归 | [C++98 版 5/5](../artifacts/course-xp/evidence/legacy.log)，含半帧重连、重复序号、CRC 与失联恢复。[现代版 5/5](../artifacts/course-xp/evidence/modern.log) |
| 厂商候选程序 | [独立编译及参数拒绝记录](../artifacts/vendor-xp/make.log)，只验证缺失配置、65535 和模块 4 被拒绝。没有用有效参数启动真实总线 |

## 实验室边界

[厂商候选包](https://github.com/hyh-npu/yanjiu-xunlian/releases/download/v0.1.0/vendor-xp.zip) 不包含厂商驱动和 DLL。请按 [上机方案](xp-delivery.md) 先确认型号、独立通道、驱动和样例。厂商目标由 scripts\build_vc6_vendor.bat 独立生成，使用 vendor\obj、vendor\lib 和 vendor\bin。四个厂商节点必须显式给出 ExcConfig 已确认的 MIL1553_DEVICE_NUM、MIL1553_MODULE_NUM。格式校验只排除缺失与非法输入，不证明设备真实存在。

本轮未验证板卡状态位更新、命令周期、硬件 RAM 中的旧数据判定、物理 RS232 和 30 分钟长稳。sim_bus 重启仍需整套重启。MFD 停发检测以帧更新为依据，不检测上游采样冻结。硬件联调前，不能把软件的 RT 掉线测试结果套用到厂商分支。五个窗口为独立显示程序，若课程要求每个窗口与通信同进程，仍需做对应集成。
