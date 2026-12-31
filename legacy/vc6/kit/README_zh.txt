MIL-STD-1553 五角色运行包说明（Windows XP / VC6 构建产物）
============================================================

一、正确运行配置
1. 目录平铺：run.bat、stop.bat、kit_ctl.vbs、本说明与以下 XP 程序 放在同一目录：
   sim_bus.exe、adc_node.exe、ins_node.exe、mc_node.exe、mfd_node.exe、bc_node.exe、nav_view.exe
   （把 build_vc6.bat 生成的 build\bin\*.exe 复制到 run.bat 旁边，不要保留 build\bin 层级）。
2. 系统要求：Windows XP 自带 cscript.exe（WSH 5.6，含 WMI）和 netstat.exe 可正常工作。
3. 网络配置（run.bat 固定使用 TCP 回环，无需 COM 口或 com0com）：
   - sim_bus 监听 127.0.0.1:55553；ADC/INS/MC、BC 都连接该端口。
   - MFD 监听 127.0.0.1:55554（TCP 串口链路服务端）；BC 作为客户端连接 127.0.0.1:55554。
   - 角色地址：ADC=RT1（子地址1，10字），INS=RT2（子地址1，12字），MC=RT3（子地址1，6字）。
   - 启动前 55553 与 55554 必须空闲（跳过 MFD 时不检查 55554，该端口由替换的 MFD 占用）。
4. 运行：在 kit 目录双击 run.bat，或在 cmd 中执行 run.bat（等同于 run.bat all）。
   启动顺序：sim_bus -> ADC/INS/MC -> MFD -> BC，步骤间等待约 1 秒。
   启动前会检查 cscript.exe、kit_ctl.vbs、所需 exe 文件、端口占用和上次残留进程；
   任何检查失败都不会启动新进程。
5. run.bat 启动后自行退出，通信进程最小化，五个 MFC 窗口读取同机同角色的共享快照。
   关闭显示窗口不会停止通信。要重开某个窗口，在此目录运行 nav_view.exe MFD
   （或 ADC、INS、MC、BC）。手动重开的窗口需自行关闭。显示依赖 MFC42.dll。
   LIVE 表示本地节点最近有数据，RT 的 LIVE 不等于 BC 已成功接收。BC 和 MFD
   在源失效时显示 DEGRADED，失效字段显示 ---。500 ms 未更新显示 NO DATA。
   本机每个角色只运行一份。跨机使用时请在各节点所在机器启动相应显示窗口。
6. 停止请运行 stop.bat。它按同一目录中 mil1553_kit_pids.txt 记录的 PID 和完整路径
   终止本次仿真。不要编辑这个文件。请解压至可写目录，不要从压缩包内部运行。
   此脚本仅用于仿真，不用于厂商板卡进程。
二、单角色替换命令
  run.bat all    启动全部：sim_bus、adc、ins、mc、mfd、bc
  run.bat adc    跳过 ADC：不检查/不启动 adc_node.exe；自行启动你的 ADC（RT1，连 127.0.0.1:55553）
  run.bat ins    跳过 INS：自行启动你的 INS（RT2，连 127.0.0.1:55553）
  run.bat mc     跳过 MC：自行启动你的 MC（RT3，连 127.0.0.1:55553）
  run.bat bc     跳过 BC：sim_bus、RT、MFD 照常启动；MFD 在 55554 等待连接；
                 你的 BC 需连接总线 127.0.0.1:55553 和 MFD 127.0.0.1:55554
  run.bat mfd    跳过 MFD：不检查/不启动 mfd_node.exe；请先启动你的 MFD 并监听
                 TCP 127.0.0.1:55554，再执行本命令（BC 连接失败会重试约 10 秒）
  说明：跳过角色时该角色 exe 不需要存在，sim_bus 及其余角色仍检查文件。
  替换 exe 可放在任意位置/用任意名字，但端口、RT 地址、子地址、字数和帧协议必须一致。
  替换 MFD/BC 时两者仍用 TCP 模式：MFD 监听 55554，BC 连接 55554。
  COM 串口模式：run.bat 不使用；如需真实 COM，请停掉本包后手动分别启动
  bc_node.exe 与 mfd_node.exe，加参数 --serial-mode com --com-port COMx --baud 115200，
  并使用同一对虚拟串口（如 com0com 的 COM10<->COM11）。

三、掉线表现
1. 跳过某 RT，或 adc/ins/mc 进程退出、未注册：
   BC 读取对应数据块失败，invalid_mask 置位（ADC=1，INS=2，MC=4），BC 继续运行、
   每周期重试并改发降级帧（type=2，附加无效掩码）；MFD 仅对该角色显示
   "ADC INVALID" / "INS INVALID" / "MC INVALID"，其余角色正常刷新。
   该 RT 重启并重新注册后，下一次成功读取会自动清除 INVALID 并恢复，无需重启其他节点。
2. sim_bus 退出：
   BC 的 1553 传输全部失败，invalid_mask=7，MFD 显示三项 INVALID；RT 的 bus 循环结束，
   BC 持续失败且不会自动重连。需 stop.bat 后重新 run.bat。
3. MFD 通信进程退出时，BC 在检测到写入失败后尝试重连约 10 秒。超时后需重启 BC。
   若只关闭 MFC 窗口，不需要重启 BC。
4. BC 退出或被跳过时，MFD 在约 500 ms 内无新帧后打印 LINK LOST，继续监听。
   新 BC 连上并发送有效帧后打印 LINK RESTORED。重复序号和 CRC 错误不续期。
   本包按 BC 100 ms 一帧设计，若另设接近或超过 500 ms 的发帧周期会出现超时提示。

四、排错
- 提示 "missing: xxx.exe"：把对应 XP exe 复制到 run.bat 同级；跳过该角色时不需要它的 exe。
- 提示端口占用：用 netstat -an 找到占用 55553/55554 的程序并先关闭；此时 run.bat 不会启动节点。
  提示 "nodes from a previous run are still running"：先运行 stop.bat，或关闭上次的节点窗口。
- 无窗口/窗口一闪而过：在该目录打开 cmd 手动运行单个程序查看报错，例如：
  sim_bus.exe --port 55553
  mfd_node.exe --serial-mode tcp --serial-port 55554
  bc_node.exe --bus-port 55553 --serial-mode tcp --serial-port 55554
- 全部 INVALID：确认 sim_bus 已启动且 55553 可达；确认 RT 编号为 1/2/3 且都连 55553；
  若 sim_bus 曾重启，所有节点都需重启。
- MFD 无数据：确认 MFD 已监听 55554 且 BC 的 10 秒连接重试未超时；BC 应输出
  "[BC] connected to MFD serial (tcp) 127.0.0.1:55554"；替换 MFD 需兼容 BC 的 TCP 帧协议。
- 找不到 cscript/kit_ctl.vbs 或 WMI 失败：run.bat/stop.bat 依赖 XP 自带的 cscript.exe
  与 WMI 服务；若被精简或禁用，只能手工在各 cmd 窗口逐个启动 exe，并逐个关闭这些窗口。
- 各节点输出在各自控制台窗口，没有额外日志文件。stop.bat 需与 run.bat 由同一 Windows
  用户运行（状态文件位于本包的可写目录）。
