**English** | [简体中文](HARDWARE.zh-CN.md)

# Huawei Qingyun L420x Hardware & Subsystem Status

> Stage scale (`DEVICE-GUIDELINES.md`): `Stage 0` (Early Bring-up) -> `Stage 1` (Minimal Boot) -> `Stage 2` (Graphical Bring-up) -> `Stage 3` (Hardware Adaptation) -> `Stage 4` (Daily-Driver Ready).

| Subsystem | Hardware / Target | Status | Notes |
| :--- | :--- | :---: | :--- |
| SoC & Boot Chain | HiSilicon `Kirin 9000C` (Qingyun L420x PC) | `Working` | Linux kernel boots into early userspace |
| Debug & Shell | Ethernet Serial Debug & `HDC` | `Working` | Ethernet serial transport and `HDC` shell verified |
| Display & Rendering | Laptop Panel / DRM-KMS / CPU & GPU | `In Progress` | Bringing up CPU rendering and display output |
| Storage & Partitions | Internal SSD / Rootfs & `/data` | `In Progress` | Base mount operational; standard fstab and layout cleanup ongoing |
| Keyboard & Touchpad | Built-in Laptop Keyboard & Touchpad | `Planned` | Pending input HAL and keymap adaptation |
| Audio | Speakers / Microphone / 3.5mm Jack | `Planned` | Pending audio route adaptation |
| Connectivity | Ethernet / Wi-Fi / Bluetooth | `In Progress` | Ethernet debug working; Wi-Fi and Bluetooth planned |
| USB & External Video | USB-A / Type-C / DisplayPort / HDMI | `Planned` | Pending host controller and display output adaptation |
| Power & Thermal | Battery / Charging / ACPI / Suspend | `Planned` | Pending power management and thermal tuning |
| Camera & Biometrics | Built-in Webcam / Fingerprint | `Planned` | Pending peripheral and authentication pipeline adaptation |
