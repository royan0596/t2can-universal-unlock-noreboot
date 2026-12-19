# T2CAN Universal Unlock · No-Reboot Edition

**English** | [简体中文](README.zh-CN.md)

A maintained derivative of T2CAN Universal Unlock for LilyGO T2CAN, combining
the existing No-Reboot Edition with lighting strobe controls, Summon-related
settings, bilingual dashboards, and targeted runtime hardening.

**Repository:** [royan0596/t2can-universal-unlock-noreboot](https://github.com/royan0596/t2can-universal-unlock-noreboot)
**Development base:** v3.30.3 No-Reboot Edition · **Latest documented update:** 2026-12-20

> **Experimental vehicle CAN firmware.** New features have passed selected
> offline tests and firmware builds, not validation on the intended vehicle.
> This firmware sends CAN messages to vehicle controllers; a successful save,
> TX counter, or build is not proof of physical operation or safety. Use only
> in controlled research/bench environments, not on public roads or where
> unexpected behavior could endanger people or property.

## Project overview

This repository keeps its upstream history and acknowledgements. It is a
modified integration, not a claim that the original firmware was authored here.
The current code and documentation are published on `main`; no feature-branch
selection is needed to see this integration.

| Area | Included functionality |
|---|---|
| No-Reboot Power-Up | Retains the existing wake-up replay implementation for EAP / TLSSC restoration |
| Lighting | High-beam and rear-fog strobe runtime, permissions, status and English/Chinese controls |
| Summon | Range-related runtime/settings/API plus a separate read-only session monitor |
| Vehicle configuration | Existing profile/topology selection and feature-specific gates |
| Existing controls | Preserves inherited NAG, Advanced EAP, Auto Blinker and S3XY/BLE components |
| Dashboard | Existing settings/diagnostics with bilingual controls and explicit unknown/unconfirmed states |

Function availability is feature- and profile-specific. This table is a source
inventory, not a declaration that every feature works on every supported profile.

## What changed on 2026-12-20

### Added

- Ported the lighting strobe modules from `febelery/t2can-universal-unlock@22da7b14`.
- Connected the real lighting send path and persistent high-beam/rear-fog permissions; defaults remain OFF.
- Added the Summon range settings/runtime/API and bilingual controls, alongside read-only session telemetry.
- Included reproducible host fixtures for cancellation, restoration, recovery and UI timing.

### Hardened and fixed

- Serialized relevant driver-command observation with final lighting enqueue.
- Restored the observed stock rear-fog request after a burst or permission OFF.
- Rejected previously prepared decisions after setting cancellation or CAN recovery.
- Added final checks for USB-transition, maintenance and task-stop holds.
- Moved lighting NVS writes outside the shared TX barrier; let the worker sleep when fully OFF.
- Fixed saves interrupted by navigation, stale response expiry, and JSON/dashboard field mismatches.
- Preserved the original No-Reboot implementation and shared core sender files.

See the [detailed port notes](docs/PORT-2026-12-20.md) and [changelog](CHANGELOG.md)
for exact scope, test counts and limitations.

## Compatibility and behavior boundaries

- **Lighting transmission in this port:** Model Y Legacy with Body CAN A /
  Chassis CAN B only. Other lighting profiles/topologies are rejected.
- Permission switches are not immediate lamp switches. Enabling permission
  alone does not start a strobe; the runtime still checks its inputs and gates.
- The Summon range module has separate support/freshness rules. It does not
  increase Bluetooth or network range, and real distance behavior is unverified.
- The intended evaluation configuration is a 2022 China-delivered Model Y,
  HW3, physical stalk and rear fog lamp, infotainment 2026.26.200.11. This is
  a configuration reference, **not** a tested compatibility claim.
- Previous upstream reports of No-Reboot success do not validate the newly
  ported features in this repository.

## Validation status

| Check | Recorded result |
|---|---|
| Targeted offline regressions | Selected commands passed; not an all-repository test claim |
| New boundary coverage | 25 host/VM scenarios passed |
| Lighting concurrency fixture | 50 repeated host runs passed |
| Ordinary lighting source comparison | Five scenarios, 85 mock enqueue attempts matched |
| English / Chinese firmware | Both compiled and linked successfully |
| Dashboard gzip | English 89,802 B; Chinese 93,701 B |
| Bench / recorded CAN replay / vehicle | Not performed for this port |

Legacy preview-only UI/integration contracts still need migration. They are
not counted as passing. Already-enqueued frames cannot be recalled; identical
self-echo and driver payloads can remain ambiguous; physical lamp restoration,
vehicle acceptance and worst-case scheduling latency are not established.

## Build and test

1. Use the repository sources for the intended revision and select the correct
   vehicle profile and physical wiring; do not infer wiring from a profile name.
2. Prepare Arduino CLI, the required ESP32 core/libraries and Python dashboard
   dependencies. The recorded build used Arduino CLI 1.6.1 and ESP32 Core 3.3.12.
3. Build both language variants with the repository script:

   ```powershell
   .\Compile-T2CAN-Variants.ps1 -ProjectPath . -ArduinoCli arduino-cli
   ```

4. Run the new offline fixtures with Python, Node and a C++17 compiler:

   ```powershell
   python -B -X utf8 tests/test_port_hardening_host.py
   node tests/test_lighting_ui.js
   node tests/test_summon_range_ui.js
   ```

For MSVC, use an x64 Developer/Native Tools shell. Test executables are built
in temporary directories; these commands do not connect to a vehicle.

**Binary warning:** the inherited files in `Final-Build/` were not updated for
this source integration. They must not be treated as builds of the current
`main`. No vehicle-validated release or new binary release is published by
this documentation update.

## Files worth reading

- [Port scope and validation](docs/PORT-2026-12-20.md)
- [Change history](CHANGELOG.md)
- `Compile-T2CAN-Variants.ps1` — bilingual staging and build script
- `tests/test_port_hardening_host.py` — targeted host regression entry point

## Upstream projects and acknowledgements

The following sources and their contributors remain acknowledged:

- [xs-deep/t2can-universal-unlock-noreboot](https://github.com/xs-deep/t2can-universal-unlock-noreboot)
  — direct No-Reboot Edition base for this repository.
- [06066060606060/t2can-universal-unlock](https://github.com/06066060606060/t2can-universal-unlock)
  — upstream Universal Unlock project from which the No-Reboot Edition was forked.
- [CARyanChan/P4can-universal-noreboot](https://github.com/CARyanChan/P4can-universal-noreboot)
  — reference for the No-Reboot wake-up replay approach (`eapnr4`).
- [febelery/t2can-universal-unlock](https://github.com/febelery/t2can-universal-unlock)
  — reference source for the lighting and Summon-related port, pinned to `22da7b14`.

Upstream dashboard references are retained for context, not presented as this
repository's deployed UI: [English demo](https://06066060606060.github.io/t2can-universal-unlock/)
and [Chinese demo](https://06066060606060.github.io/t2can-universal-unlock/index-zh-cn.html).

## License

The existing [GPLv3 license text](LICENSE.txt), upstream history and source
notices are retained. This integration does not replace original authorship
or provide a warranty of vehicle compatibility or safety.
