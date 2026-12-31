# 组员协作说明

第一次参与先完成 [README 的故障恢复实验](README.md)。不会使用 Git 也可以先跑程序。提交问题时写明运行环境、跳过的角色、操作步骤、期望与实际结果，附窗口截图或相关几行日志。

## 怎样提交改动

用自己的 GitHub 账号接受仓库邀请。在装有 Git 的开发机上克隆项目，XP 实验机只需接收源码或运行包。以下以修改 INS 显示为例。

```sh
git clone https://github.com/hyh-npu/yanjiu-xunlian.git
cd yanjiu-xunlian
git switch -c feature/ins-display
```

修改后检查文件清单，只提交自己负责的文件。

```sh
git status --short
git add legacy/vc6/apps/nav_view.cpp
git diff --cached
git commit -m "调整 INS 窗口显示"
git push -u origin feature/ins-display
```

在 GitHub 新建指向 main 的 Pull Request，说明改了什么、如何验证、还有哪些未测。若只有读取权限，先把问题和复现步骤给负责人。

## 怎样验证

- 仅改绘图时，保留通信节点，关闭旧视图，从新构建目录执行 `nav_view.exe INS`。同角色不要重复启动通信节点。
- 修改数据布局前先和 BC、MFD 负责人确认字数、单位、顺序及失效掩码。同步更新[数据契约](docs/project-overview.md)和相关测试。
- Linux 回归见[使用手册](docs/user-manual.md)。VC6 构建见[兼容版说明](legacy/vc6/README.md)。只在 Linux 验证过的改动请注明尚未上 XP。
- 不提交个人凭据、机器配置、系统镜像、SDK、驱动和编译产物。发布程序从 Releases 获取。
