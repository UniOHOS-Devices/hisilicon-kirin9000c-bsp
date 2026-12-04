**English** | [简体中文](README.zh-CN.md)

# UniOHOS-Devices / hisilicon-kirin9000c-bsp

**OpenHarmony / HarmonyOS Hardware Adaptation Layer (BSP) for HiSilicon `Kirin 9000C` Silicon**

> **Early Development & Compliance**: UniOHOS is under active development and interfaces may change. Public repositories contain source code, recipes, and documentation only (no proprietary firmware or prebuilt commercial images); see [`LEGAL.md`](https://github.com/UniOHOS/.github/blob/main/LEGAL.md) for full compliance and non-affiliation terms.

> **Repository Status**: Stage 1 DRM/KMS and CPU display sources plus the board profile for Huawei Qingyun L420x are published. The GPL-3.0-derived HDI VDI implementation is intentionally not included. Native OpenHarmony desktop bring-up is in progress; RenderService registers SA10 but SA10 is not visible to Foundation yet, so there is no native first frame.

---

## Scope & Architecture

This repository hosts the open-source userspace hardware adaptation layer (`Apache-2.0`) shared across HiSilicon `Kirin 9000C` platforms in **UniOHOS**. Devices sharing `Kirin 9000C` reuse `common/` userspace modules and isolate board-specific PC/device configuration under `profiles/<vendor>/<model>/` on `main`.

| Directory | Purpose |
| :--- | :--- |
| [`common/`](common/) | Shared `Kirin 9000C` userspace adaptation modules (DRM/KMS display, CPU/GPU rendering bridge, debug/HDC, input, audio, connectivity, power, and `UniOHOS/recovery` platform bindings). |
| [`profiles/huawei/qingyun-l420x/`](profiles/huawei/qingyun-l420x/) | Board profile, init/mount configuration, and hardware adaptation status matrix for **Huawei Qingyun L420x** (PC). |

---

## In-Progress Devices

- [`profiles/huawei/qingyun-l420x/`](profiles/huawei/qingyun-l420x/): **Huawei Qingyun L420x** — [Hardware & Subsystem Status](profiles/huawei/qingyun-l420x/HARDWARE.md) (**Stage 1: Minimal Boot**)

---

## Related Repositories

- **Kernel, DeviceTree & ACPI (`GPL-2.0-only`)**: [`UniOHOS-Devices/hisilicon-kirin9000c-kernel`](https://github.com/UniOHOS-Devices/hisilicon-kirin9000c-kernel)
- **Core Platform & Build Tooling**: [`UniOHOS/core`](https://github.com/UniOHOS/core), [`UniOHOS/builder`](https://github.com/UniOHOS/builder), [`UniOHOS/recovery`](https://github.com/UniOHOS/recovery)
- **Device Registry**: [`UniOHOS/devices`](https://github.com/UniOHOS/devices) (register `devices/huawei/qingyun-l420x/` once bring-up sources and manifest are ready)
- **Porting Guidelines**: [`DEVICE-GUIDELINES.md`](https://github.com/UniOHOS/.github/blob/main/DEVICE-GUIDELINES.md)

## License & Compliance

- Licensed under the [Apache License, Version 2.0](LICENSE); see [`NOTICE`](NOTICE).
- **Compliance & Contributing**: Source and configuration only (zero proprietary binaries); commits require DCO 1.1 sign-off (`git commit -s`). See [`LEGAL.md`](https://github.com/UniOHOS/.github/blob/main/LEGAL.md) and [`CONTRIBUTING.md`](https://github.com/UniOHOS/.github/blob/main/CONTRIBUTING.md).
- **Non-Affiliation**: Independent open-source community, not affiliated with any silicon or device vendor; brand names are used solely for hardware compatibility identification.
