# T2CAN Universal Unlock · 免重启版

[English](README.md) | **简体中文**

面向 LilyGO T2CAN 的 T2CAN Universal Unlock 衍生维护项目。在原有免重启版基础上，
整合灯光爆闪、召唤相关设置、中英文控制页面，并对取消、恢复和状态显示进行针对性加固。

**当前仓库：** [royan0596/t2can-universal-unlock-noreboot](https://github.com/royan0596/t2can-universal-unlock-noreboot)
**开发基线：** v3.30.3 免重启版 · **最近文档更新：** 2026-12-20

> **实验性车辆 CAN 固件。** 新增功能目前通过的是选定离线测试与固件构建，尚未通过目标车辆验收。
> 本项目直接向车辆控制器发送 CAN 报文；保存成功、发送计数增长或编译成功，都不代表物理功能有效或安全。
> 仅面向受控研究、台架和代码审查环境，不应在公共道路或可能危及人身、财产的场景中使用。

## 项目定位

本仓库保留上游历史、来源链接和作者致谢，是基于已有工程的修改与整合，不将上游成果声明为本项目原创。
当前代码及说明直接发布在 `main`，打开仓库首页即可查看，不需要切换到功能分支。

| 模块 | 当前包含的内容 |
|---|---|
| 断电免重启 | 保留原版 EAP / TLSSC 唤醒补发实现 |
| 灯光 | 远光、后雾灯爆闪运行模块、权限保存、状态及中英文操作 |
| 召唤 | 距离相关运行模块、配置/API，以及独立只读会话监测 |
| 车型配置 | 保留已有车型、总线拓扑选择及各功能自己的门控 |
| 原有控制 | 保留继承的 NAG、Advanced EAP、Auto Blinker、S3XY/BLE 等组件 |
| 控制页面 | 保留设置与诊断，并明确显示未知、过期和写入未确认状态 |

这是一份源码功能清单，不表示所有功能在所有车型上均已验证可用。各功能的支持范围应分别核对。

## 2026-12-20 新增与优化

### 新增功能

- 从 `febelery/t2can-universal-unlock@22da7b14` 移入灯光爆闪相关模块。
- 接入真实灯光发送链路及远光、后雾灯权限设置；权限默认关闭，可保存。
- 新增召唤距离运行模块、配置/API 和中英文操作，同时保留独立只读会话监测。
- 附带可复现的取消、恢复、灯态请求及页面时序边界测试。

### 优化与修复

- 将相关驾驶命令观察与灯光最终入队串行化，防止取消处理完成后继续提交旧决定。
- 爆闪结束或关闭权限时，恢复软件观察到的原后雾灯请求。
- 通过设置取消代次和 CAN 恢复周期校验，拒绝关闭、切换或恢复后的旧发送决定。
- 补充 USB 切换、维护、任务停止等最终发送准入检查。
- 灯光 NVS 写移出共享 TX barrier；全部关闭时 worker 等待通知，避免持续轮询。
- 修复保存中途离开页面后读取卡住、慢响应延长显示有效期，以及 JSON 与页面字段不一致。
- 保留原有免重启实现及共享核心发送文件。

完整范围、代码边界与验证记录摘要见[移植说明](docs/PORT-2026-12-20.md)和[更新日志](CHANGELOG.md)。

## 适用范围与行为边界

- **本轮灯光发送仅支持：Model Y Legacy + Body CAN A / Chassis CAN B。** 其他灯光车型/拓扑拒绝。
- 权限开关不是立即点灯开关，打开权限本身不会启动爆闪；运行时仍需满足输入与传输门控。
- 召唤距离模块有独立的车型和新鲜度规则，不会增强蓝牙或网络通信距离，实际距离效果尚未实证。
- 目标评估配置为 2022 年中国交付 Model Y、HW3、实体拨杆、后雾灯、车机 `2026.26.200.11`。
  这只是配置基准，**不是已经测试通过的兼容性承诺**。
- 上游此前的免重启实车报告，不等于本次新增功能在本仓库或目标车辆上已验收通过。

## 验证状态

| 检查项 | 已记录结果 |
|---|---|
| 定向离线回归 | 选定命令通过，不代表全仓测试全绿 |
| 新增边界场景 | 25 条 host/VM 场景通过 |
| 灯光并发夹具 | 主机重复 50 轮通过 |
| 普通灯光来源对照 | 5 个场景、85 次模拟入队尝试记录一致 |
| 中英文固件 | 两种语言均已实际编译、链接成功 |
| 页面 gzip | 英文 89,802 B；中文 93,701 B |
| 台架、CAN 实录回放、实车 | 本次移植尚未进行 |

旧预览 UI/联合测试合同仍待迁移，没有计入通过。
已经进入控制器队列的帧不能撤回；完全相同的自回显与人工输入可能无法区分；
物理灯态恢复、车辆接受结果及最坏调度延迟，均不能由当前主机测试证明。

## 构建与测试

1. 使用目标提交的源码，核对车型配置与实际物理接线，不从车型名称推断总线已正确连接。
2. 准备 Arduino CLI、所需 ESP32 core/依赖库及 Python 页面打包依赖。
   已记录构建使用 Arduino CLI 1.6.1、ESP32 Core 3.3.12。
3. 使用仓库脚本构建两种语言：

   ```powershell
   .\Compile-T2CAN-Variants.ps1 -ProjectPath . -ArduinoCli arduino-cli
   ```

4. 安装 Python、Node 和 C++17 编译器后，可运行新增离线回归：

   ```powershell
   python -B -X utf8 tests/test_port_hardening_host.py
   node tests/test_lighting_ui.js
   node tests/test_summon_range_ui.js
   ```

MSVC 请在 x64 Developer/Native Tools 命令环境运行。测试编译物位于临时目录，上述命令不会连接车辆。

**镜像提醒：** 仓库继承的 `Final-Build/` 文件没有随这次源码集成更新，不能当作当前 `main` 的编译产物。
本次说明更新不发布经过实车验证的固件，也不创建新的二进制 Release。

## 主要文档与入口

- [移植范围、优化和验证边界](docs/PORT-2026-12-20.md)
- [历史更新记录](CHANGELOG.md)
- `Compile-T2CAN-Variants.ps1`：中英文 staging 与构建脚本
- `tests/test_port_hardening_host.py`：本轮定向主机回归入口

## 来源、借鉴与致谢

保留以下项目链接及其贡献者的署名来源：

- [xs-deep/t2can-universal-unlock-noreboot](https://github.com/xs-deep/t2can-universal-unlock-noreboot)
  ：本仓库直接采用的免重启版基线。
- [06066060606060/t2can-universal-unlock](https://github.com/06066060606060/t2can-universal-unlock)
  ：免重启版所 Fork 的 Universal Unlock 上游工程。
- [CARyanChan/P4can-universal-noreboot](https://github.com/CARyanChan/P4can-universal-noreboot)
  ：断电免重启唤醒补发思路的参考来源（`eapnr4`）。
- [febelery/t2can-universal-unlock](https://github.com/febelery/t2can-universal-unlock)
  ：灯光及召唤相关模块的移植参考，本次固定提交 `22da7b14`。

原上游页面演示链接也作为参考保留：[英文演示](https://06066060606060.github.io/t2can-universal-unlock/)、
[中文演示](https://06066060606060.github.io/t2can-universal-unlock/index-zh-cn.html)。这些是上游页面，**不是本仓库已部署的控制页面**。

## 许可证

保留已有 [GPLv3 许可证文本](LICENSE.txt)、上游历史及源码声明。
本次整合不替代原作者署名，也不提供车辆兼容性或安全保证。
