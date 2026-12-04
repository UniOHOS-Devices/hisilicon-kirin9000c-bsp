[English](README.md) | **简体中文**

# UniOHOS-Devices / hisilicon-kirin9000c-bsp

**海思麒麟 9000C（`Kirin 9000C`）芯片平台用户态硬件适配层（BSP，面向 HarmonyOS PC / OpenHarmony）**

> **开发阶段、合规脱敏说明与共建邀请**
>
> 当前项目仍处于**早期积极完善阶段**，相关文档、接口与仓库结构后续可能会发生重大变更，暂不具备生产稳定性，使用前请充分知悉相关风险。
>
> 同时，出于开源许可证、第三方商标与合规性考虑，公开仓库中的部分代码、配置与路径已作**脱敏、参数化或裁剪处理**，不包含任何闭源固件或不适合公开托管的内容；开发者在自有设备上构建或适配时，需结合自身环境阅读相关代码并自行修订、配置或补充后方可正常使用。十分欢迎各位开发者通过 Issue、Discussions 与 Pull Request 积极加入 UniOHOS，一起完善各模块与更多机型支持。

> **法律与商标非官方免责声明**
>
> **UniOHOS** 是面向鸿蒙生态移植开发与多硬件平台适配的独立非营利开源技术社区。
> 1. **非官方声明**：本社区与华为技术有限公司（Huawei）、开放原子开源基金会（OpenAtom Foundation）、小米科技有限责任公司（Xiaomi）、高通（Qualcomm）、联发科（MediaTek）、Arm Limited 或任何终端制造商**均无隶属、合作、授权或官方背书关系**。文档中提及的 `OpenHarmony`、`HarmonyOS`、`鸿蒙`、`Xiaomi`、`HyperOS`、`XRING`、`玄戒`、`Snapdragon`、`Dimensity` 等名称均为各自权利人的商标，此处仅依据商标法「指示性合理使用（Nominative Fair Use）」原则客观描述兼容硬件与接口规格。
> 2. **零专有二进制托管原则**：`UniOHOS` 与 `UniOHOS-Devices` 旗下所有 Git 源码仓库仅存放原创开源代码、构建配方与文档；**绝不存储、托管或再分发任何提取自商业零售设备的专有系统镜像、闭源动态库、闭源内核模块、可信应用、闭源固件或商业应用包**。

---

## 仓库职责与目录结构

本仓库承载 **UniOHOS** 社区面向海思 `Kirin 9000C` 芯片平台的开源用户态硬件适配代码（`Apache-2.0`）。同芯片多机型统一在单一 `main` 分支演进，共享 `common/` 芯片通用适配层，并通过二级目录 `profiles/<厂商>/<机型>/` 隔离各设备的板级配置与硬件状态矩阵。

| 目录 | 职责说明 |
| :--- | :--- |
| [`common/`](common/README.zh-CN.md) | `Kirin 9000C` 芯片通用用户态适配模块（DRM/KMS 显示合成、CPU/GPU 渲染桥接、调试与 HDC、输入、音频、网络、电源管理及 `UniOHOS/recovery` 平台适配）。 |
| [`profiles/huawei/qingyun-l420x/`](profiles/huawei/qingyun-l420x/README.zh-CN.md) | **华为擎云 L420x**（PC）的板级配置、启动参数与硬件适配状态总表。 |

---

## 已接入 / 适配中设备

- [`profiles/huawei/qingyun-l420x/`](profiles/huawei/qingyun-l420x/README.zh-CN.md)：**华为擎云 L420x** — [硬件与子系统状态表](profiles/huawei/qingyun-l420x/HARDWARE.zh-CN.md)（`Stage 1 基础可启动与调试就绪`）

---

## 关联仓库与贡献规范

- **配套内核与设备树/ACPI 仓（`GPL-2.0-only`）**：[`UniOHOS-Devices/hisilicon-kirin9000c-kernel`](https://github.com/UniOHOS-Devices/hisilicon-kirin9000c-kernel)
- **核心平台与构建工具**：[`UniOHOS/core`](https://github.com/UniOHOS/core)、[`UniOHOS/builder`](https://github.com/UniOHOS/builder)、[`UniOHOS/recovery`](https://github.com/UniOHOS/recovery)
- **设备总索引仓**：[`UniOHOS/devices`](https://github.com/UniOHOS/devices)（完成基础里程碑后，可向该仓提交 PR 注册 `devices/huawei/qingyun-l420x/` 档案）
- **移植指南与开源合规准则**：[`DEVICE-GUIDELINES.zh-CN.md`](https://github.com/UniOHOS/.github/blob/main/DEVICE-GUIDELINES.zh-CN.md) | [`LEGAL.zh-CN.md`](https://github.com/UniOHOS/.github/blob/main/LEGAL.zh-CN.md)

所有提交均须带有 DCO 1.1 原创声明签名（`git commit -s`），严禁提交任何闭源二进制文件，并须通过自动合规门禁检查。

## 开源许可

本仓库采用 [Apache License, Version 2.0](LICENSE) 开源发布，详见 [`NOTICE`](NOTICE)。
