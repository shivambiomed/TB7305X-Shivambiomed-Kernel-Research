# Lenovo Tab M7 (`TB-7305X`) — Kernel Source & Technical Research

![Platform](https://img.shields.io/badge/Platform-MediaTek%20MT8765%20(MT6739)-blue)
![Linux](https://img.shields.io/badge/Linux-4.4.146+-green)
![Android](https://img.shields.io/badge/Android-9%20(Pie)-brightgreen)
![KernelSU](https://img.shields.io/badge/KernelSU-v0.9.5-orange)
![License](https://img.shields.io/badge/Kernel-GPLv2-lightgrey)
![Docs](https://img.shields.io/badge/Research%20%26%20Scripts-All%20Rights%20Reserved-red)

Clean, camera-fixed **Linux 4.4.146+** kernel source, complete hardware & subsystem research, and verified AVB v1-signed **KernelSU** release for the **Lenovo Tab M7 (`TB-7305X`, MediaTek `MT8765WB` / `mt6739`, PowerVR RGX GPU, firmware `S000125_220209_ROW`)**.

- **Technical Research Notes:** [`RESEARCH.md`](RESEARCH.md)
- **Licensing & Attribution:** [`LICENSE`](LICENSE) | [`NOTICE`](NOTICE)
- **Verified Release:** [`v1.0-fixed`](https://github.com/shivambiomed/TB7305X-Shivambiomed-Kernel-Research/releases/tag/v1.0-fixed)

> **Warning:** Do **not** flash or boot TWRP on this device. Use `fastboot flash boot` and `adb` only. Always back up your stock `boot` image before flashing.

---

## Device Specifications

| Specification | Details |
| :--- | :--- |
| **Device** | Lenovo Tab M7 (`TB-7305X` / `7305X`) |
| **SoC / Platform** | MediaTek `MT8765WB` (`mt6739` platform, `mt8765_P` board) |
| **CPU** | 4× ARM64 Cortex-A53 (tuned ceiling `1.378 GHz`, stock voltage) |
| **GPU** | PowerVR RGX (tuned ceiling `482.5 MHz` @ `1.15 V` stock) |
| **RAM** | 2 GB (`1945736 kB` total) |
| **Firmware Target** | Android 9 (Pie) / `S000125_220209_ROW` |
| **Kernel Version** | `4.4.146+` (`#11 SMP PREEMPT Fri Jan 1 10:13:47 UTC 2027`) |
| **Toolchain** | Android Clang 6.0.2 (`4691093`) + GCC 4.9 binutils |
| **Root / SELinux** | KernelSU `v0.9.5` / SELinux `Enforcing` |

---

## Key Highlights

- **Camera Fixed (`CMDQ` + `ISPSYS` + `gc5035mipi_raw`):**
  - Implements CVE-2020-0069-era CMDQ metadata-op ioctls (`nr 20–24`) matching stock `libdpframework.so`.
  - Fixes the ISPSYS `0x1500xxxx` black-screen bug in `cmdq_core_subsys_from_phys_addr()` by routing absent DTS entries through `CMDQ_SPECIAL_SUBSYS_ADDR`.
  - Integrates `gc5035mipi_raw` (5 MP, 2-lane MIPI RAW, ID `0x5035`) alongside `gc2375hmipi_raw`, `gc2375hmipi_front_raw`, `sp2509_mipi_raw`, and `sp2509front_mipi_raw`, including `SENSOR_FEATURE_GET_MIPI_PIXEL_RATE` / `GET_PIXEL_RATE` and `imgsensor_cfg_table.c` power sequences.
- **Full Stock Vendor Module Support:** Preserves stock `vermagic` (`4.4.146+ SMP preempt mod_unload modversions aarch64`) so all 7 vendor modules (`wlan_drv_gen2`, `wmt_chrdev_wifi`, `gps_drv`, `fmradio_drv`, `bt_drv`, `wmt_drv`, `fpsgo`) load cleanly.
- **Safe Zero-Overvolt OPP Tuning:** CPU `1378 / 1326 / 1274 MHz` and GPU `482.5 MHz` at stock voltages.
- **KernelSU `v0.9.5` (SELinux Enforcing):** Scoped `u:r:init:s0` → `u:r:su:s0` exception solely for `/data/adb/ksud` under `MNT_NOSUID`.

---

## Download & SHA-256 Verification

From the [`v1.0-fixed`](https://github.com/shivambiomed/TB7305X-Shivambiomed-Kernel-Research/releases/tag/v1.0-fixed) release, download:
- `boot_ksu_shivambiomed_signed.img` (`8,623,154` bytes)
- `SHA256SUMS.txt`

Expected SHA-256 hash:
```text
08e02a0edc7dfcf656ae0843ff2e404050695547b1fdba18db13ff150f7ffdc7  boot_ksu_shivambiomed_signed.img
```

Verify before flashing:

**Linux / macOS / WSL:**
```bash
sha256sum -c SHA256SUMS.txt
```

**Windows (PowerShell):**
```powershell
Get-FileHash -Algorithm SHA256 .\boot_ksu_shivambiomed_signed.img
```

---

## Flashing Instructions

```bash
# 1. Reboot into bootloader
adb reboot bootloader

# 2. Confirm fastboot connection
fastboot devices

# 3. Flash the verified signed boot image
fastboot flash boot boot_ksu_shivambiomed_signed.img

# 4. Reboot into Android
fastboot reboot
```

Verify the running kernel after boot:
```bash
adb shell cat /proc/version
```
Expected:
```text
Linux version 4.4.146+ (Shivambiomed@TB7305X) (Android (4691093 based on r316199) clang version 6.0.2 ...) #11 SMP PREEMPT Fri Jan 1 10:13:47 UTC 2027
```

---

## Building from Source

Prerequisites:
- Linux build host (Ubuntu 22.04/24.04 or WSL2)
- Android Clang 6.0.2 (`4691093`, r316199) and `aarch64-linux-android-4.9` binutils
- Your own local stock `boot.img` and AVB v1 signing keypair/certificate placed inside `./repack/` (never committed!)

```bash
export CLANG_DIR=/path/to/clang-4691093
export GCC_DIR=/path/to/aarch64-linux-android-4.9
export RDIR=/path/to/repack
export OUT_DIR=./release_out

./scripts_tb7305x/build_and_sign.sh clang boot_ksu_shivambiomed_signed.img \
  --ksu --stock-abi --allow-crc-mismatch
```

See [`scripts_tb7305x/build_and_sign.sh`](scripts_tb7305x/build_and_sign.sh) and [`scripts_tb7305x/sign_avb1.py`](scripts_tb7305x/sign_avb1.py) for all flags and AVB v1 verification steps.

---

## Ownership, Attribution & Anti-Kanging Policy

**Copyright (c) 2026-2027 Shivambiomed (Shivam Singh Bhardwaj / Shivam Kumar).**

- **Linux Kernel Source (`GPLv2`):** In full compliance with the GNU General Public License v2 (`COPYING`), the Linux kernel source code and kernel driver modifications in this repository are freely available under GPLv2.
- **Research Documentation, Scripts & Branding (`All Rights Reserved`):** All original technical research (`RESEARCH.md`), documentation (`README.md`), custom build/AVB signing scripts (`scripts_tb7305x/*`), helper utilities (`efuse_read.c`), release packaging, and **Shivambiomed** branding are **All Rights Reserved**.
- **Anti-Kanging Prohibition:** Unauthorized re-uploading, mirroring without explicit credit and a direct link back to this repository (`https://github.com/shivambiomed/TB7305X-Shivambiomed-Kernel-Research`), repackaging release binaries, or claiming this work as one's own (**kanging**) on **GitHub**, **XDA Developers**, **Telegram**, or any other platform is **strictly prohibited** and may result in **DMCA takedown** enforcement.
- **Required Credit:** Any legitimate fork, derivative kernel build, or research reference **must** visibly credit **Shivambiomed (Shivam Singh Bhardwaj / Shivam Kumar)** and link directly to this official repository.
