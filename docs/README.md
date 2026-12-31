# 项目文档索引

首次联调请先看 [XP 组员版](course-build.md) 和 [运行包说明](../legacy/vc6/kit/README_zh.txt)。现场按 [交付方案](xp-delivery.md) 推进，每次复制一份 [联调记录](lab-run-template.md)。

本目录集中存放 1553B 导航 MFD 仿真系统的项目文档。第一次接触本项目时，按下面的顺序阅读即可。

| 顺序 | 文档 | 适合谁 | 内容 |
| --- | --- | --- | --- |
| 1 | [项目概览](project-overview.md) | 全部成员 | 背景、课程要求、目标、架构、协议、技术路线、状态、风险和分工 |
| 2 | [使用手册](user-manual.md) | 开发/测试/演示人员 | Linux 和 Windows XP 的构建、运行、测试、COM、MFC、厂商 SDK 和排错 |
| 3 | [架构设计手册](architecture.md) | 核心开发/报告撰写 | 详细设计原则、MCH API、网线协议、模块和阶段 |
| 4 | [验收检查表](acceptance.md) | 组长/验收人员 | 课程要求对照、已验证项和剩余缺口 |
| 5 | [MFC 接入说明](mfc-integration.md) | 前端组员 | 如何把节点业务接入 MFC 窗口 |
| 6 | [真实硬件对接说明](hardware-integration.md) | 硬件联调人员 | 板卡、驱动、COM、测试计划和现场注意事项 |
| 7 | [VC6 验证记录](evidence/vc6-verification.md) | 验收/报告人员 | Windows XP + VC6 的实际验证摘要与日志索引 |

## 快速入口

- 只想运行：看[使用手册](user-manual.md)的“Linux 快速开始”或“Windows XP 快速开始”。
- 只想看验证结果：看[VC6 验证记录](evidence/vc6-verification.md)。
- 要接 MFC：看[MFC 接入说明](mfc-integration.md)，并参考 `legacy/vc6/tests/mfc_smoke.cpp`。
- 要接真实板卡：看[真实硬件对接说明](hardware-integration.md)。
- 要写设计报告：从[项目概览](project-overview.md)的背景、需求、架构、协议和测试章节取材。

## 证据目录

`docs/evidence/` 保存可复核的验证材料：

```text
evidence/
├── vc6-verification.md
├── vc6-logs/
│   ├── build-fresh-boot.log
│   ├── build-core.log
│   ├── build-tests.log
│   ├── test-core.log
│   ├── test-mch.log
│   ├── adc.log
│   ├── ins.log
│   ├── mc.log
│   ├── bc.log
│   ├── mfd.log
│   ├── sim_bus.log
│   ├── com_bc.log
│   ├── com_mfd.log
│   ├── com_status.txt
│   ├── mfc_build.log
│   └── vendor_build.log
└── screenshots/
    ├── winxp-mfcwin.png
    ├── winxp-com-bc.png
    ├── winxp-com-mfd.png
    ├── winxp-vendorbuild2.png
    ├── winxp-freshlog.png
    └── winxp-vl-15.png
```

日志原始内容来自 Windows XP 虚拟机；更大的 `winxp.qcow2`、安装 ISO 和截图原件保留在仓库外的 `vm/` 目录，入口见[虚拟机说明](user-manual.md)。

## 当前状态摘要

- Linux 两套构建各通过 5 项测试，XP 通过两项单测及五个 MFC 视图联调。
- [当前证据](../artifacts/course-xp/evidence/) 与 [早期工具链记录](evidence/vc6-verification.md) 分开存放。
- 尚待真实板卡、物理串口、长稳和课程界面验收。

## 文档维护约定

1. 修改数据字段或字表时，同步更新 [architecture.md](architecture.md) 和 [project-overview.md](project-overview.md)。
2. 修改 MCH API 时，补 `tests/test_mch.cpp` 或 `legacy/vc6/tests/test_mch.cpp`，并更新验收表。
3. 修改构建脚本或命令时，同步更新 [user-manual.md](user-manual.md) 和 [README.md](../README.md)。
4. 新版本日志与截图放在对应发布目录的 evidence 下，在 [验收表](acceptance.md) 登记。保留历史原件。
5. 不要在本目录写容易过期的绝对路径；仓库外文件用 `../../vm/`，厂商 SDK 用 `ExcCD/` 说明。
