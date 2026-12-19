> ⚠️ **Research / educational firmware only**
>
> This project interacts with a Tesla vehicle CAN bus. It is intended for controlled bench testing, code review, and research environments only.
>
> It sends signals directly to vehicle controllers; it is **not** a physical steering-wheel command. **Do not use it on public roads or in any situation where unsafe behavior could put people or property at risk.**
>
> You are responsible for your own testing, wiring, configuration, and compliance with local laws.

**English** | [简体中文](README.zh-CN.md)

> **Forked from:** [06066060606060/t2can-universal-unlock](https://github.com/06066060606060/t2can-universal-unlock)
>
> **No-Reboot Power-Up is adapted from:** [CARyanChan/P4can-universal-noreboot](https://github.com/CARyanChan/P4can-universal-noreboot)

---

# T2CAN Universal Unlock v3.30.3 (No-Reboot Edition)

## Experimental lighting and Summon range port — 2026-12-20

This branch ports lighting strobe and Summon range settings/runtime from
`febelery/t2can-universal-unlock@22da7b14` into this No-Reboot Edition.
It is an **experimental integration, not a vehicle-validated release**.

- Added real CAN-backed high-beam and rear-fog strobe controls, persistent
  permissions (default OFF), and English/Simplified Chinese dashboard controls.
- Added the Summon range runtime/settings/API and a separate read-only session
  monitor. Neither an enabled switch nor TX counters prove vehicle acceptance.
- Hardened driver cancellation ordering, original rear-fog request restoration,
  setting cancellation generations, recovery epochs, and transport holds.
- Fixed interrupted dashboard saves and stale status expiry; moved lighting NVS
  writes outside the shared TX barrier and made transport status a locked snapshot.
- Preserved the existing No-Reboot implementation and shared core sender files.
- Both language variants compiled and linked. New host regression fixtures are
  included; older preview-only UI/integration contracts still need migration.

Lighting transmission in this port is restricted to **Model Y Legacy + Body CAN A /
Chassis CAN B**. Other lighting profiles/topologies are rejected. Permissions can
be saved; enabling a permission alone does not start a strobe.

See [port notes and validation limits](docs/PORT-2026-12-20.md) and
[changelog](CHANGELOG.md). The historical vehicle results below concern the earlier
No-Reboot implementation, **not** validation of this new port. Existing
`Final-Build/` binaries were not replaced and must not be assumed to match these sources.


**Major Universal Release for LilyGO T2CAN**  
**Release date:** 2026-12-16 (original: 2026-11-20)

## Test Vehicle

| Item | Value |
|---|---|
| Vehicle | Model Y Legacy |
| Infotainment version | 2026.26.300.12 |
| Power supply | Glovebox power |

### v3.30.3 (No-Reboot Edition)

- Restore TLSSC for Model Y L
- Added Chinese language variant
- Added **No-Reboot Power-Up** (EAP / TLSSC restore): caches the patched `0x331` frame and replays it on vehicle wake, **resolving the repeated infotainment reboot issue**
- Added Simplified Chinese README ([README.zh-CN.md](README.zh-CN.md))

**[Dashboard](https://06066060606060.github.io/t2can-universal-unlock/)**  
**[Dashboard simulation (Chinese)](https://06066060606060.github.io/t2can-universal-unlock/index-zh-cn.html)**

## ☕ Support the Project

**Coding takes time and coffee — if this project helps you, a cup of coffee is a lovely way to keep it going. Thank you for your support!**

| WeChat tip QR | Alipay QR |
|---|---|
| <img src="assets/donate-wechat.jpg" width="250" alt="WeChat tip QR code"> | <img src="assets/donate-alipay.jpg" width="250" alt="Alipay QR code"> |

---



### v3.30.2
- Added Model S/X MCU2 HW3 profile (HW2.5 compatible)
- Fixed R79 injection delay after AP disengage
- Added experimental FSD Visualisation panel (this will block AP activation and cause autopark errors!)
- Added Service Mode entry
- Reorganized settings for a better overview
- Auto lane change enable for Standard AP

### v3.28+
- Experimental Continuous AP
- Independent ISA chime suppression
- Increased OTA receive idle timeout from 5 to 30 seconds
- Added detailed upload error messages and improved retry handling
- Prevented duplicate uploads and false "success" messages
- The new timeout applies after installing and booting this version
- Clearer feature names and short descriptions

### v3.26
- Fixed initial setup recovery, added clear save-error messages, prevented duplicate saves
- Added USB CAN logging and persistent listen-only mode (not for everyone)
- ISA suppression independent from NAG Killer
- Improved long diagnostic text layout on mobile screens

### v3.23
- Improved CAN reliability, including safer BUS-OFF recovery and expanded error diagnostics
- Simplified CAN A reception, immediate single-frame processing
- Removed completed or obsolete LAB tools, including Lane Graph, Parked 0x3FD Injection, and Blind Spot Injection Monitor
- Fixed dashboard API recovery and mobile dropdown touch handling
- Made Disable Driver Monitoring a standalone production feature, decoupled from Nag Killer
- Promoted Visual Speed Control from LAB to Settings and removed 0x3FD from its name
- Preserved existing AP, CAN health, signal freshness, routing, and transport safety checks
- See [CHANGELOG](CHANGELOG.md) for more

## 🔧 Verified real-vehicle environment (reboot issue resolved)

| Item | Configuration |
|---|---|
| Vehicle | **Model Y Legacy** (old Model Y · Standard Model 3/Y profile) |
| Infotainment version | **2026.26.300.12** |
| Power supply | **Glovebox power** |
| CAN topology | CAN A = Body, CAN B = Chassis (standard BODY + CHASSIS) |
| Result | With this firmware's No-Reboot Power-Up, **the infotainment reboot issue is resolved** |

> Requires the `Model Y Legacy` + `BODY + CHASSIS` configuration, with both **Banned Car** and **TLSSC Restore** enabled.

## 📋 3.0 Release Highlights

- **One Universal firmware** supporting five Model 3/Y/YL vehicle profiles.
- **multiple operating modes:**
  - Nag-killer + EU Unlock
  - Advanced EAP + EU Unlock
  - Nag-killer + Advanced EAP + EU Unlock (Model Y L only)
- **Profile-based CAN topology and turn-signal routing** instead of separate firmware branches or manual transport selection.
- **Direct S3XY Button Bluetooth support** for up to **3 registered buttons**.
- **Runtime Bluetooth Master ON/OFF without MCU reboot**, while preserving saved devices, bonds, mappings, and Auto Connect settings.
- **Reworked Auto Blinker** with profile-aware routing and direction-specific ALC availability gating.
- **Independent R79 engine** with immediate reassertion and independent periodic refresh.
- **Summon Monitor** separated from R79 ownership.
- **Off-Highway ALC BETA** added as a normal vehicle feature.
- **TLSSC Highway Block** added: TLSSC can optionally turn **OFF on highways / controlled-access roads**.
- **CAN Research Capture** with Snapshot, RAW Transition, and Auto ALC Transition modes.
- **Dedicated LAB research area** for R79, ULC Blind Spot, ACC Follow Distance, and CAN capture.
- **New mobile dashboard architecture** with HOME, DEVICES, SETTINGS, and LAB.
- **Configurable Wi-Fi AP**, tiered reset behavior, and expanded CAN/BLE diagnostics.
- **Stronger CAN recovery safety** through the new TX recovery barrier / epoch model.
- **Added optional Pause NAG at 0 km/h** — default OFF
- **Added topology-aware feature gating** for Advanced EAP, Body controls, NAG and EU Unlock

**Advanced EAP**
- Automatically activates the turn signal.
- Delay can be configured from the dashboard.
- All lane-change safety features are maintained.
- The turn signal starts only when the vehicle requests a lane change.
- Lane changes can always be cancelled: on screen, using the open-door button, or using a S3XY button.

**EU Unlock**
- Bypass the R79 EU restriction in AP.
- Expand Summon range to ±85 m.
- Expanded lateral acceleration limits.
- Lane changes near forks are not disabled (EAP).
- Instantaneous lane change on blinker (EAP).
- No lane-change timeout once initiated (EAP).
- Automatically takes forks and exits (EAP).
- Toggle to activate TLSSC (EAP).

**NAG-Killer**
- eliminate the "hands on the wheel" prompt while using Autopilot/FSD*

---

## 🚙 Supported profiles

| Configuration | NAG Killer | Advanced EAP | Pedal Map | EU Unlock |
|---|:---:|:---:|:---:|:---:|
| **Model YL · Party + Body** | ✅ | ✅ | ✅ | ✅ |
| **Standard Model 3/Y · Body + Chassis** | ❌✅ | ✅ | ✅ | ✅ |
| **Standard Model 3/Y · Party + Chassis** | ✅ | ❌ | ❌ | ✅ |

> Model 3 Highland requires selecting the installed turn-control type during profile setup. Other supported profiles automatically use the Stalk configuration.

## 🔧 Hardware Target

This code is adapted for the **LilyGO / T-2Can**.

| Device | CAN Interface | CAN Bus | Function |
|---|---|---|---|
| LilyGO / T-2Can | CAN A — MCP2515 | Body CAN | |
| LilyGO / T-2Can | CAN B — TWAI | Chassis CAN | |

## 🧩 Main features

### 🛡️ Vehicle-profile safety

A saved Vehicle Profile determines the CAN topology, turn-signal route, supported features, and profile-specific restrictions.

On first boot or after a major migration, firmware remains in a fail-closed setup state until a valid profile is saved:

- CAN transmission and injection are disabled.
- CAN recovery supervision is disabled.
- Bluetooth is not started.
- Wi-Fi and the Profile Setup page remain available.

> Migrating from pre-Universal v2.x firmware intentionally erases NVS before creating the Universal bootstrap configuration.

### 🚦 Advanced EAP and Auto Blinker

Advanced EAP can automatically request a turn signal when the vehicle requests a lane change, with configurable delay and retained cancellation options through the screen, door-open action, or S3XY button.

Auto Blinker is profile-aware and validates the requested direction before transmission:

- `DAS_autoLaneChangeState` must permit the requested left or right maneuver.
- The condition is checked when the request is armed and again when it fires.
- A lane becoming unavailable during the delay cancels the pending action.
- NOA must remain eligible through the configured stabilization interval.
- Door-open or S3XY cancellation can apply a shared, configurable pause; triggering cancel again releases it early.

> Direct S3XY left/right blinker actions remain independent from the Auto Blinker enable, stabilization, and pause states.

### 🔁 R79 and Summon

The production R79 path applies a fixed policy to accepted stock frames:

- `UI_applyEceR79` bit 19: forced to `0`.
- `UI_hardCoreSummon` bit 47: forced to `1`.
- SmartSummonOnly bit 18: selectable in **Settings → Summon** as `FORCE 0` or `STOCK`.

Each accepted stock mux1 frame is echoed with a bounded 2 ms queue wait. Each accepted mux2 frame schedules one +150 ms refresh. The LAB page now exposes a read-only R79 status card rather than transport/timing experiments.

A separate always-on Summon Monitor provides state observation, gate telemetry, ACA/SPR monitoring, park-state monitoring, and queue/transport telemetry.

### 🔌 No-Reboot Power-Up (EAP / TLSSC restore)

Normally, the EU Unlock path only rewrites `0x331` frame by frame. The vehicle reads its DAS configuration once when the infotainment system boots; if the patched `0x331` is not on the bus at that moment, the infotainment latches the restricted configuration and requires a manual reboot. In practice this can appear as repeated black-screen reboots while the car is in Park.

The wake-up replay approach is adapted from [CARyanChan/P4can-universal-noreboot](https://github.com/CARyanChan/P4can-universal-noreboot) (`eapnr4`), with the issues described below further fixed in this build.

This firmware adds a bounded wake-up replay window (internally `eapnr4`):

- Caches the latest patched **6-byte** `0x331` frame in NVS (`eapnr/frame6`).
- Opens a replay window on the first vehicle frame after the vehicle wakes from sleep (Chassis CAN quiet for at least 10 s), or after a power-on/brownout boot (treated as having just been quiet) on the first vehicle frame.
- Replays the cached frame at 10 Hz, ahead of the infotainment reading its DAS configuration, for at most 60 s or 600 frames.
- Yields immediately whenever the vehicle is sending its own `0x331` (replay resumes only after 6 s of silence), never alternating with stock frames.
- Ends the window when the bus is quiet for 1 s; **never transmits into a sleeping bus**.
- If `0x331` goes silent again (indicating the infotainment has rebooted), the window can reopen within the **same power cycle**, up to **3 times per power-up**, provided the Chassis bus is active.
- An MCU software reset, OTA, watchdog reset, or runtime toggle does not open a window by itself; only a fresh power-on/brownout boot or an observed vehicle wake is eligible.
- Replay uses the shared CAN TX barrier and respects administrative hold, USB passive mode, route checks, and Summon admission checks. NVS writes are performed in `loop()`.

**Requirements**

- Standard Model 3/Y profile (Model Y Legacy/Juniper, Model 3 Legacy/Highland) with **CAN B routed to Chassis** (`Body + Chassis` or `Party + Chassis`).
- **Banned Car** and **TLSSC Restore** must both be enabled. Not available on Model Y L or Model S/X.
- Toggle: **Settings → No-Reboot Power-Up** (default ON). Status is available in `/api/service-mode/stats` under the `eapNr` field; the toggle is saved via `/api/service-mode/eapnr`.

**The reboot issue is resolved.** The old implementation ended the replay window as soon as any stock `0x331` frame was seen; if the infotainment rebooted again within the same power cycle, there was no further replay — this was the source of the repeated black-screen reboots in Park. The window now yields instead of ending, and reopens in a bounded way when `0x331` goes silent again. Previously fixed defects: wrong 8-byte cache/replay length (the stock frame is 6 bytes), replaying into a sleeping bus and waking the vehicle network, replaying only on the device's first power-up under constant power, and alternating with stock frames when the stock interval exceeded 2 s.

> Note: This No-Reboot feature applies only to the standard Model 3/Y configurations above and cannot replace a manual reboot as a fallback.

### 💪 NAG Killer and AP Right Scroll

NAG Killer remains profile-gated. Mode H Rev.4 is available as a production profile in **Settings → NAG KILLER** with these defaults:

- Primary torque: 1.80–2.60 Nm
- Wait: 0.90–3.00 s
- Refractory: 0.50–1.50 s
- Opposite carrier: 0.10–0.60 Nm
- Tiered Hands-On thresholds: 0.40 / 2.00 Nm
- Visual Warning Rescue: ON after 0.5 s
- Hard pause while stopped

AP Right Scroll is available in Settings for Model Y L and standard Model 3/Y profiles. A newly detected visual warning triggers an immediate UP/DOWN pair; if the warning stays active, it repeats every 1–5 seconds (default: 2 seconds). Physical right-scroll input always has priority.

### 🔘 S3XY Button support

- Register up to **three S3XY Buttons**.
- Enable or disable Bluetooth Master at runtime without rebooting.
- Saved devices, bonds, button mappings, and Auto Connect settings are retained.
- S3XY actions can control direct blinkers, lane-change cancellation, and CAN research capture.

## 🧪 Dashboard and LAB

The mobile dashboard has four persistent sections:

| Section | Purpose |
|---|---|
| **HOME** | Status and quick controls |
| **DEVICES** | S3XY / Bluetooth devices |
| **SETTINGS** | Supported production features and system configuration |
| **LAB** | Experimental tools and CAN research |

### 🔬 LAB tools

> ⚠️ LAB is intended for controlled research only.

- Read-only R79 status and bit telemetry.
- Experimental **Disable Driver Monitoring (NAG)** control using `0x3FD` mux1 bit 43, where supported.
- ULC Blind Spot research modes: Stock, Standard, Aggressive, and Mad Max.
- Auto Lane Change experiment.
- CAN capture: Snapshot, Raw Transition, and Auto ALC Transition.

> CAN Research Capture is RX-only: it observes and exports CAN traffic but does not replay captured frames.

## 📶 Wi-Fi and resets

### 📡 Wi-Fi access point

Default access point:

| Setting | Default |
|---|---|
| SSID | `T2CAN-****` |
| Password | `12345678` |
| Dashboard | [http://192.168.4.1](http://192.168.4.1) |

SSID and password can be changed from the dashboard. Applying a Wi-Fi change restarts only the access point; CAN, BLE, and the MCU continue running.

### ♻️ Reset options

| Action | What it clears | What it preserves |
|---|---|---|
| Reset Firmware Settings | Normal firmware settings | Vehicle profile, Wi-Fi, and S3XY/Bluetooth data |
| Reset Bluetooth Data | S3XY registry, mappings, bonds, discovery/cache | Bluetooth Master and Global Auto Connect settings |
| Factory Reset | All NVS data | Nothing; returns to Vehicle Profile Setup |

## 🔧 Hardware note

> ⚠️ Remove the two **120 Ω termination resistors** if they are not appropriate for your wiring. Leaving them in place can cause CAN signal errors.

<img width="407" height="180" alt="LILYGO-T-2CAN_9" src="https://github.com/user-attachments/assets/0d272b7e-bd82-408f-9ca1-239e6dab44d5" />
