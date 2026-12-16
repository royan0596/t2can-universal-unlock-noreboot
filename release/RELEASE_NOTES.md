# T2CAN Universal Unlock v3.30.3（免重启版 / No-Reboot Power-Up）

基于 [06066060606060/t2can-universal-unlock](https://github.com/06066060606060/t2can-universal-unlock) v3.30.3。
断电免重启（No-Reboot Power-Up）功能借鉴自 [CARyanChan/P4can-universal-noreboot](https://github.com/CARyanChan/P4can-universal-noreboot)。

## 本次更新

- **解决车机反复重启问题**：断电免重启功能在车辆唤醒时提前补发缓存的补丁 `0x331`，旧实现收到原车 `0x331` 就结束补发窗口、导致同一上电周期再次重启后不再补发的问题已修复；窗口改为让位，并在 `0x331` 再次静默时最多重开 3 次。
- 缓存最近一次补丁后的 6 字节 `0x331` 到 NVS；车辆唤醒（Chassis 总线安静 ≥10 秒后出现报文）或断电上电/欠压复位后，以 10 Hz 补发，最长 60 秒 / 600 帧。
- 原车发送 `0x331` 时让位（静默 6 秒后恢复），总线安静 1 秒结束窗口，不向休眠总线发送。
- 同时修复：8 字节缓存/补发长度错误、向休眠总线补发唤醒整车网络、常电供电下只在首次上电补发、与原车帧交替发送。
- 新增简体中文 README（`README.zh-CN.md`）；中英文 README 均新增 Fork / 借鉴署名与新的赞赏说明。
- 离线模拟页面（`docs/index.html`、`docs/index-zh-cn.html`）已更新，设置页包含「断电免重启 / No-Reboot Power-Up」卡片，支持模拟开关与状态显示。

## 实车验证环境

| 项目 | 配置 |
|---|---|
| 车型 | Model Y 旧款（Model Y Legacy · 标准 Model 3/Y 配置） |
| 车机版本 | 2026.26.300.12 |
| 供电方式 | 手套箱供电 |
| 结果 | 使用断电免重启功能后，车机重启问题已解决 |

## 使用条件

- 标准 Model 3/Y 配置（Model Y Legacy/Juniper、Model 3 Legacy/Highland），CAN B 路由到 Chassis（Body + Chassis 或 Party + Chassis）。
- 同时开启 **Banned Car（被封车辆）** 和 **TLSSC Restore（TLSSC 恢复）**。Model Y L 和 Model S/X 不支持。
- 开关位置：**设置 → 断电免重启**（默认开启）。

## 固件文件

| 文件 | 说明 |
|---|---|
| `T2CAN-Universal-v3.30.3-LP_YL.OTA.bin` | 英文界面，网页 OTA 更新 |
| `T2CAN-Universal-v3.30.3-LP_YL.zh-CN.OTA.bin` | 中文界面，网页 OTA 更新 |
| `T2CAN-Universal-v3.30.3-LP_YL.FULLFLASH.merged.bin` | 英文界面，完整刷写 |
| `T2CAN-Universal-v3.30.3-LP_YL.zh-CN.FULLFLASH.merged.bin` | 中文界面，完整刷写 |

- OTA 文件通过固件更新页面上传。
- FULLFLASH 文件需从地址 `0x0` 完整刷写（如 ESP Flash Download Tool / esptool）。
- `T2CAN-Universal-v3.30.3-LP_YL-noreboot-source.zip` 为完整源码包。

## 校验

`SHA256SUMS.txt` 提供各固件与源码包的 SHA-256 校验值。

## 注意

本项目仅限研究 / 学习用途，请勿在公共道路或任何可能危及人身、财产安全的情况下使用。详细说明见仓库内的 `README.zh-CN.md` 与 `README.md`。
