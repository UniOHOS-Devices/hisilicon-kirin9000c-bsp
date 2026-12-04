**English** | [简体中文](README.zh-CN.md)

# UniOHOS-Devices / hisilicon-kirin9000c-bsp

**Hardware Adaptation Layer (BSP) for HiSilicon Kirin 9000C Silicon (HarmonyOS PC / OpenHarmony)**

> **Early Development & Compliance Sanitization Notice**
>
> UniOHOS is currently under **active early development**. Documentation, interfaces, and repository layouts may undergo major breaking changes and are **not yet considered stable**; please understand the risks before testing or relying on any component.
>
> For open-source license, trademark, and compliance reasons, parts of the code, configurations, and paths in these public repositories have been **sanitized, parameterized, or omitted**, and no proprietary firmware or non-public workarounds are included. Developers building on their own hardware will need to review the source and locally configure, revise, or supplement relevant sections to use them properly. Developers and device porters are warmly welcome to join via Issues, Discussions, and Pull Requests to improve the ecosystem together.

> **Legal & Trademark Notice**
>
> **UniOHOS** is an independent, non-profit open-source community dedicated to OpenHarmony ecosystem porting and multi-platform hardware adaptation.
> 1. **Non-Affiliation**: UniOHOS is **NOT** affiliated with, endorsed by, sponsored by, or authorized by Huawei Technologies Co., Ltd., the OpenAtom Foundation, Xiaomi Corporation, Qualcomm Incorporated, MediaTek Inc., Arm Limited, or any device manufacturer. Product and technology names such as `OpenHarmony`, `HarmonyOS`, `Xiaomi`, `HyperOS`, `XRING`, `Snapdragon`, `Dimensity`, and `Arm` are trademarks of their respective owners and are referenced strictly under **Nominative Fair Use** to describe hardware compatibility and interface specifications.
> 2. **Zero Proprietary Binary Hosting**: UniOHOS and UniOHOS-Devices Git repositories host **ONLY** original open-source source code, build recipes, and documentation. **Zero bytes** of proprietary system images, closed-source shared libraries, closed-source kernel modules, trusted applications, proprietary firmware, or commercial packages are stored, hosted, or redistributed.

---

## Scope & Architecture

This repository hosts the open-source userspace hardware adaptation layer (`Apache-2.0`) shared across HiSilicon `Kirin 9000C` platforms in the **UniOHOS** community. Devices sharing the `Kirin 9000C` silicon share `common/` userspace modules and isolate board-specific PC/device configuration under `profiles/<vendor>/<model>/` on the single `main` branch.

| Directory | Purpose |
| :--- | :--- |
| [`common/`](common/) | Shared `Kirin 9000C` userspace adaptation modules (display/DRM-KMS, CPU/GPU rendering bridge, debug/HDC, input, audio, connectivity, power, and `UniOHOS/recovery` platform bindings). |
| [`profiles/huawei/qingyun-l420x/`](profiles/huawei/qingyun-l420x/) | Board profile, init/mount configuration, and hardware adaptation status matrix for **Huawei Qingyun L420x** (PC). |

---

## Supported / In-Progress Devices

- [`profiles/huawei/qingyun-l420x/`](profiles/huawei/qingyun-l420x/): **Huawei Qingyun L420x** — [Hardware & Subsystem Status](profiles/huawei/qingyun-l420x/HARDWARE.md) (`Stage 1: Bootable Shell & Debug Ready`)

---

## Related Repositories & Compliance

- **Kernel, DeviceTree & ACPI (`GPL-2.0-only`)**: [`UniOHOS-Devices/hisilicon-kirin9000c-kernel`](https://github.com/UniOHOS-Devices/hisilicon-kirin9000c-kernel)
- **Core Platform & Build Tooling**: [`UniOHOS/core`](https://github.com/UniOHOS/core), [`UniOHOS/builder`](https://github.com/UniOHOS/builder), [`UniOHOS/recovery`](https://github.com/UniOHOS/recovery)
- **Supported Device Registry**: [`UniOHOS/devices`](https://github.com/UniOHOS/devices) (submit a PR adding `devices/huawei/qingyun-l420x/` once bring-up reaches documented milestones)
- **Porting Guidelines & Compliance Policy**: [`DEVICE-GUIDELINES.md`](https://github.com/UniOHOS/.github/blob/main/DEVICE-GUIDELINES.md) | [`LEGAL.md`](https://github.com/UniOHOS/.github/blob/main/LEGAL.md)

All commits must include a DCO 1.1 `Signed-off-by:` trailer (`git commit -s`) and pass the automated hygiene gate.

## License

Licensed under the [Apache License, Version 2.0](LICENSE). See [`NOTICE`](NOTICE).
