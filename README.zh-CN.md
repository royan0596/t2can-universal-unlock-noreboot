> ⚠️ **仅限研究 / 学习用途的固件**
>
> 本项目会与特斯拉车辆的 CAN 总线交互，仅面向受控台架测试、代码审查和研究环境。
>
> 它直接向车辆控制器发送信号，**并不是**物理方向盘操作。**请勿在公共道路或任何可能危及人身、财产安全的情况下使用。**
>
> 测试、接线、配置以及遵守当地法律法规，均由你自行负责。

[English](README.md) | **简体中文**

> **本项目 Fork 自：** [06066060606060/t2can-universal-unlock](https://github.com/06066060606060/t2can-universal-unlock)
>
> **断电免重启功能借鉴自：** [CARyanChan/P4can-universal-noreboot](https://github.com/CARyanChan/P4can-universal-noreboot)

---

# T2CAN Universal Unlock v3.30.3（免重启版）

## 实验性灯光与召唤距离移植 — 2026-12-20

本分支将 `febelery/t2can-universal-unlock@22da7b14` 的灯光爆闪及召唤距离相关运行模块、设置移入本免重启版。
**这是实验性代码集成，不是已通过实车验收的发布版本。**

- 新增真实 CAN 发送链路的远光/后雾灯爆闪，权限默认关闭并可保存，中英文页面均提供操作和状态。
- 新增召唤距离运行模块、配置/API，以及独立只读会话监测；开关开启或发送计数增长不等于车辆接受。
- 加固人工取消顺序、后雾灯原请求恢复、设置取消代次、CAN 恢复周期及传输禁止状态。
- 修复保存时离开页面导致的读取卡住、延迟响应的状态过期问题；灯光 NVS 写不再持有共享 TX barrier，传输状态改为锁内快照。
- 保留已有免重启实现及共享核心发送文件。
- 中英文固件均已实际编译、链接；新增可复现主机边界测试。旧预览 UI/联合测试合同仍待迁移，不能称全仓测试通过。

本轮灯光发送只支持 **Model Y Legacy + Body CAN A / Chassis CAN B**；其他车型/拓扑拒绝。
权限开关不是立即点灯开关，打开权限本身不触发爆闪。

详见[移植说明、优化与验证边界](docs/PORT-2026-12-20.md)及[更新日志](CHANGELOG.md)。
下文历史实车结果仅属于此前免重启实现，**不代表本次新增功能通过实车验证**。
仓库原有 `Final-Build/` 镜像没有随本次源码更新，请勿当作本次编译产物使用。


**LilyGo T2CAN 通用固件重要版本**
**发布日期：** 2026-12-16（原文：2026-11-20）

## 实车环境

| 项目     | 配置           |
| -------- | -------------- |
| 车型     | Model Y 旧款   |
| 车机版本 | 2026.26.300.12 |
| 供电方式 | 手套箱供电     |

### v3.30.3（免重启版）

- 恢复 Model Y L 的 TLSSC
- 新增中文语言变体
- 新增 **断电免重启**（No-Reboot Power-Up，EAP / TLSSC 恢复）功能：缓存补丁后的 `0x331` 报文，在车辆唤醒时补发，**解决车机反复重启问题**
- 新增简体中文 README（本文件）

**[仪表板](https://06066060606060.github.io/t2can-universal-unlock/)**
**[仪表板模拟（中文）](https://06066060606060.github.io/t2can-universal-unlock/index-zh-cn.html)**

## ☕ 支持项目

**☕ 编码不易，来杯咖啡提神——如果这个项目对你有帮助，欢迎扫码赞赏，让更新持续下去。感谢支持！**

| 微信赞赏码 | 支付宝收款码 |
|---|---|
| <img src="assets/donate-wechat.jpg" width="250" alt="微信赞赏码"> | <img src="assets/donate-alipay.jpg" width="250" alt="支付宝收款码"> |

---



### v3.30.2
- 新增 Model S/X MCU2 HW3 配置（兼容 HW2.5）
- 修复退出 AP 后 R79 注入延迟
- 新增实验性 FSD 可视化面板（会阻止 AP 激活并导致自动泊车报错！）
- 新增 Service Mode 入口
- 重新整理设置项，结构更清晰
- 标准 AP 自动变道启用

### v3.28+
- 实验性 Continuous AP
- 独立的 ISA 提示音抑制
- OTA 接收空闲超时由 5 秒延长到 30 秒
- 增加详细的上传错误信息并改进重试处理
- 防止重复上传和虚假的“成功”提示
- 新超时在安装并启动此版本后生效
- 功能名称与简短说明更清晰

### v3.26
- 修复首次设置恢复，增加明确的保存错误提示，防止重复保存
- 新增 USB CAN 日志和持久化的只听模式（并非人人适用）
- ISA 抑制与 NAG Killer 相互独立
- 改进移动端长诊断文本布局

### v3.23
- 改进 CAN 可靠性，包括更安全的 BUS-OFF 恢复和扩展的错误诊断
- 简化 CAN A 接收，立即处理单帧
- 移除已完成或过时的 LAB 工具，包括 Lane Graph、Parked 0x3FD Injection 和 Blind Spot Injection Monitor
- 修复仪表板 API 恢复和移动端下拉框触摸处理
- 把 Disable Driver Monitoring 做成独立量产功能，与 Nag Killer 解耦
- 把 Visual Speed Control 从 LAB 提升到 Settings，并去掉名称中的 0x3FD
- 保留现有 AP、CAN 健康、信号新鲜度、路由和传输安全校验
- 更多内容见 [CHANGELOG](CHANGELOG.md)

## 🔧 实车验证环境（已解决重启问题）

| 项目 | 配置 |
|---|---|
| 车型 | **Model Y 旧款**（Model Y Legacy · Standard Model 3/Y 配置） |
| 车机版本 | **2026.26.300.12** |
| 供电方式 | **手套箱供电** |
| CAN 拓扑 | CAN A = Body，CAN B = Chassis（标准 BODY + CHASSIS） |
| 结果 | 使用本固件的断电免重启功能后，**车机重启问题已解决** |

> 需使用 `Model Y Legacy` + `BODY + CHASSIS` 配置，并同时开启「被封车辆（Banned Car）」和「TLSSC 恢复」。

## 📋 3.0 版本亮点

- **一套通用固件**支持五种 Model 3/Y/YL 车型配置。
- **多种工作模式：**
  - NAG-killer + 欧版解锁
  - 高级 EAP + 欧版解锁
  - NAG-killer + 高级 EAP + 欧版解锁（仅 Model Y L）
- **基于车型配置的 CAN 拓扑与转向灯路由**，不再需要独立固件分支或手动选择传输通道。
- **直接支持 S3XY Button 蓝牙**，最多注册 **3 个按键**。
- **运行时开关蓝牙总开关而无需 MCU 重启**，同时保留已保存的设备、绑定、映射和自动连接设置。
- **重构 Auto Blinker**，按车型配置路由，并按方向校验 ALC 可用性。
- **独立 R79 引擎**，立即重申并独立周期刷新。
- **Summon Monitor** 与 R79 所有权分离。
- **Off-Highway ALC BETA** 作为普通车辆功能加入。
- **TLSSC Highway Block**：可选择在高速公路/封闭道路让 TLSSC **OFF**。
- **CAN Research Capture**：支持 Snapshot、RAW Transition 和 Auto ALC Transition 模式。
- **专用 LAB 研究区**：R79、ULC Blind Spot、ACC 跟车距离和 CAN 抓包。
- **新的移动端仪表板架构**：HOME、DEVICES、SETTINGS、LAB。
- **可配置 Wi-Fi AP**、分级重置行为以及更丰富的 CAN/BLE 诊断。
- **新的 TX 恢复屏障 / epoch 模型**带来更强的 CAN 恢复安全性。
- **新增可选的 0 km/h 暂停 NAG** — 默认 OFF
- **新增拓扑感知功能门控**，作用于 Advanced EAP、车身控制、NAG 和欧版解锁。

**Advanced EAP**
- 自动激活转向灯。
- 延迟可在仪表板配置。
- 保留所有变道安全功能。
- 仅当车辆请求变道时才打转向灯。
- 变道随时可取消：通过屏幕、开门按键或 S3XY 按键。

**欧版解锁（EU Unlock）**
- 在 AP 中绕过 R79 欧版限制。
- Summon 范围扩展到 ±85 m。
- 扩展横向加速度限制。
- 岔路口附近变道不再被禁用（EAP）。
- 打转向灯立即变道（EAP）。
- 变道开始后不再超时（EAP）。
- 自动走岔路和出口（EAP）。
- 可切换开启 TLSSC（EAP）。

**NAG-Killer**
- 在使用 Autopilot/FSD 时消除“请手握方向盘”提示*

---

## 🚙 支持的车型配置

| 配置 | NAG Killer | Advanced EAP | Pedal Map | 欧版解锁 |
|---|:---:|:---:|:---:|:---:|
| **Model YL · Party + Body** | ✅ | ✅ | ✅ | ✅ |
| **标准 Model 3/Y · Body + Chassis** | ❌✅ | ✅ | ✅ | ✅ |
| **标准 Model 3/Y · Party + Chassis** | ✅ | ❌ | ❌ | ✅ |

> Model 3 Highland 在配置车型时需要选择实际安装的转向控制类型。其他支持的配置自动使用 Stalk 配置。

## 🔧 硬件目标

本代码适配 **LilyGO / T-2Can**。

| 设备 | CAN 接口 | CAN 总线 | 功能 |
|---|---|---|---|
| LilyGO / T-2Can | CAN A — MCP2515 | Body CAN | |
| LilyGO / T-2Can | CAN B — TWAI | Chassis CAN | |

## 🧩 主要功能

### 🛡️ 车型配置安全

已保存的车辆配置决定 CAN 拓扑、转向灯路由、支持的功能以及车型特定的限制。

首次启动或大版本迁移后，固件会停留在 fail-closed 的设置状态，直到保存有效的车型配置：

- 禁用 CAN 发送与注入。
- 禁用 CAN 恢复监督。
- 不启动蓝牙。
- Wi-Fi 和配置页面保持可用。

> 从 Universal 之前的 v2.x 迁移时，固件会有意擦除 NVS，再创建 Universal 引导配置。

### 🚦 Advanced EAP 与 Auto Blinker

Advanced EAP 可在车辆请求变道时自动请求转向灯，延迟可配置，并保留通过屏幕、开门动作或 S3XY 按键取消的选项。

Auto Blinker 按车型配置工作，并在发送前校验请求方向：

- `DAS_autoLaneChangeState` 必须允许请求的左/右操作。
- 在请求 armed 和实际触发时各检查一次。
- 延迟期间某方向变为不可用会取消待执行动作。
- NOA 必须在整个稳定间隔内保持可用。
- 开门或 S3XY 取消可应用共享的可配置暂停；再次触发取消可提前解除。

> 直接 S3XY 左/右转向灯动作与 Auto Blinker 的启用、稳定和暂停状态相互独立。

### 🔁 R79 与 Summon

量产 R79 路径对可接受的原厂帧应用固定策略：

- `UI_applyEceR79` bit 19：强制为 `0`。
- `UI_hardCoreSummon` bit 47：强制为 `1`。
- SmartSummonOnly bit 18：可在 **Settings → Summon** 中选择 `FORCE 0` 或 `STOCK`。

每个可接受的原厂 mux1 帧以有界 2 ms 队列等待回显。每个可接受的原厂 mux2 帧调度一次 +150 ms 刷新。LAB 页面现在提供只读的 R79 状态卡，而不是传输/时序实验。

独立的常驻 Summon Monitor 提供状态观测、门控遥测、ACA/SPR 监控、驻车状态监控以及队列/传输遥测。

### 🔌 断电免重启（EAP / TLSSC 恢复）

正常情况下，欧版解锁路径只逐帧改写 `0x331`。车辆会在**车机启动时**读取一次 DAS 配置；如果那一刻总线上没有改写后的 `0x331`，车机就会锁存受限配置，必须人工重启车机。实际表现可能是**挂 P 档时车机反复黑屏重启**。

断电免重启的唤醒补发思路借鉴自 [CARyanChan/P4can-universal-noreboot](https://github.com/CARyanChan/P4can-universal-noreboot)（`eapnr4`），并在本版本中继续修复了下方所述的问题。

本固件增加了有界的唤醒补发窗口（内部代号 `eapnr4`）：

- 把最近一次改写后的 **6 字节** `0x331` 报文缓存到 NVS（`eapnr/frame6`）。
- 车辆从休眠醒来（Chassis CAN 至少安静 10 秒后出现第一帧车端报文），或断电上电/欠压复位后（视为刚经历过安静）出现第一帧车端报文时，打开补发窗口。
- 以 10 Hz 补发缓存帧，抢在车机读取 DAS 配置之前发出，窗口最长 60 秒 / 最多 600 帧。
- 车端自己发送 `0x331` 时立即让位（需静默 6 秒后才恢复补发），绝不与原车帧交替发送。
- 总线安静 1 秒即结束窗口；**绝不向休眠中的总线发送**。
- 如果 `0x331` 再次静默（说明车机又重启了），可在**同一上电周期**内有界地重开窗口，每次上电最多 **3 次**，且要求 Chassis 总线处于活动状态。
- MCU 软件重启、OTA、看门狗复位以及运行中切换开关本身不会开窗；只有新的断电上电/欠压复位，或观测到车辆唤醒才会开窗。
- 补发使用共享的 CAN TX 屏障，并遵守管理保持、USB passive 模式、路由校验和 Summon 准入检查。NVS 写入在 `loop()` 中执行。

**使用前提**

- 标准 Model 3/Y 配置（Model Y Legacy/Juniper、Model 3 Legacy/Highland），且 **CAN B 路由到 Chassis**（`Body + Chassis` 或 `Party + Chassis`）。
- 必须同时开启 **Banned Car（被封车辆）** 和 **TLSSC Restore（TLSSC 恢复）**。Model Y L 和 Model S/X 不支持。
- 开关位置：**设置 → 断电免重启**（默认开启）。状态可通过 `/api/service-mode/stats` 的 `eapNr` 字段查看；开关通过 `/api/service-mode/eapnr` 保存。

**重启问题已解决。** 旧实现在看到任意一帧原厂 `0x331` 时就结束补发窗口；如果车机在同一个上电周期内再次重启，就再也没有补发，这正是挂 P 档反复黑屏重启的来源。现在窗口改为让位而不结束，并在 `0x331` 再次静默时有界重开窗口。同时修正了之前的缺陷：错误的 8 字节缓存/补发长度（原车帧是 6 字节）、向休眠总线补发并唤醒整车网络、常电供电下只在设备首次上电时补发、以及原车帧间隔大于 2 秒时与真帧交替发送。

> 说明：本免重启功能仅适用于上述标准 Model 3/Y 配置，不能替代人工重启的兜底操作。

### 💪 NAG Killer 与 AP 右滚轮

NAG Killer 受车型配置门控。Mode H Rev.4 作为量产配置出现在 **Settings → NAG KILLER**，默认值：

- 主扭矩：1.80–2.60 Nm
- 等待：0.90–3.00 s
- 不应期：0.50–1.50 s
- 反向载体：0.10–0.60 Nm
- 分级 Hands-On 阈值：0.40 / 2.00 Nm
- Visual Warning Rescue：0.5 s 后开启
- 停车时硬暂停

AP 右滚轮在 Settings 中对 Model Y L 和标准 Model 3/Y 配置可用。检测到新的视觉警告时立即发送一次 UP/DOWN 组合；警告持续时每 1–5 秒重复（默认 2 秒）。物理右滚轮输入始终优先。

### 🔘 S3XY Button 支持

- 最多注册 **3 个 S3XY Button**。
- 运行时启用/禁用蓝牙总开关，无需重启。
- 保留已保存的设备、绑定、按键映射和自动连接设置。
- S3XY 动作可控制直接转向灯、变道取消以及 CAN 研究抓包。

## 🧪 仪表板与 LAB

移动端仪表板包含四个常驻分区：

| 分区 | 用途 |
|---|---|
| **HOME** | 状态与快捷控制 |
| **DEVICES** | S3XY / 蓝牙设备 |
| **SETTINGS** | 支持的量产功能和系统配置 |
| **LAB** | 实验性工具与 CAN 研究 |

### 🔬 LAB 工具

> ⚠️ LAB 仅用于受控研究。

- 只读 R79 状态与位遥测。
- 实验性 **Disable Driver Monitoring (NAG)** 控制，使用 `0x3FD` mux1 bit 43（受支持时）。
- ULC Blind Spot 研究模式：Stock、Standard、Aggressive 和 Mad Max。
- 自动变道实验。
- CAN 抓包：Snapshot、Raw Transition 和 Auto ALC Transition。

> CAN Research Capture 只收不发：它观察并导出 CAN 流量，但不会回放抓到的帧。

## 📶 Wi-Fi 与重置

### 📡 Wi-Fi 接入点

默认接入点：

| 设置 | 默认值 |
|---|---|
| SSID | `T2CAN-****` |
| 密码 | `12345678` |
| 仪表板 | [http://192.168.4.1](http://192.168.4.1) |

SSID 和密码可在仪表板修改。应用 Wi-Fi 更改只会重启接入点；CAN、BLE 和 MCU 继续运行。

### ♻️ 重置选项

| 操作 | 清除内容 | 保留内容 |
|---|---|---|
| 重置固件设置 | 普通固件设置 | 车型配置、Wi-Fi 和 S3XY/蓝牙数据 |
| 重置蓝牙数据 | S3XY 注册表、映射、绑定、发现/缓存 | 蓝牙总开关和全局自动连接设置 |
| 恢复出厂设置 | 全部 NVS 数据 | 无；返回车型配置页面 |

## 🔧 硬件注意事项

> ⚠️ 如果两个 **120 Ω 终端电阻**与你的接线不匹配，请拆除。保留它们可能导致 CAN 信号错误。

<img width="407" height="180" alt="LILYGO-T-2CAN_9" src="https://github.com/user-attachments/assets/0d272b7e-bd82-408f-9ca1-239e6dab44d5" />
