# Technical Research — Lenovo Tab M7 (`TB-7305X` / `MT8765`)

**Author:** Shivambiomed (Shivam Singh Bhardwaj / Shivam Kumar)  
**Copyright (c) 2026-2027 Shivambiomed. All rights reserved.**  
**Official Repository:** https://github.com/shivambiomed/TB7305X-Shivambiomed-Kernel-Research

> **Privacy Note:** All device-specific identifiers (serial numbers, IMEI, MAC addresses, local IP addresses, email addresses, and local workstation paths) have been intentionally redacted (`<REDACTED>`) throughout this document.

---

## 1. Device Hardware & MediaTek MT8765 Platform Architecture

| Property | Value |
| :--- | :--- |
| **Model** | Lenovo Tab M7 (`TB-7305X`) |
| **Device Codename** | `7305X` |
| **Board / Defconfig** | `mt8765_P` (`mt8765_P_custom_defconfig`) |
| **SoC / Hardware ID** | MediaTek `MT8765WB` (MT6739 platform family, `ro.board.platform=mt6739`) |
| **CPU** | Quad-core ARM64 Cortex-A53 (`processor 0..3`, `arm64-v8a`) |
| **GPU** | PowerVR RGX (`mtk_gpufreq` DVFS on `mt6739` platform) |
| **Memory** | 2 GB LPDDR3 (`MemTotal: 1945736 kB`) |
| **Firmware Base** | Android 9 (Pie), API 28, security patch `2022-01-05` (`S000125_220209_ROW`) |
| **Kernel Base** | Linux `4.4.146+` SMP PREEMPT `aarch64` |
| **Verified Build String** | `Linux version 4.4.146+ (Shivambiomed@TB7305X) (Android (4691093 based on r316199) clang version 6.0.2 ...) #11 SMP PREEMPT Fri Jan 1 10:13:47 UTC 2027` |
| **Serial / IMEI / MAC** | `<REDACTED>` |

---

## 2. Stock `boot.img` Unpack/Repack & AVB v1 Signing Workflow

- Stock firmware `S000125_220209_ROW` allocates a `16 MiB` (`16,777,216` bytes) `boot` partition using Android boot image header v1 (`pagesize=2048`).
- The bootloader validates an **AVB v1 RSA-SHA256 ASN.1 DER signature block** appended immediately after the page-aligned Android boot image payload.
- Rebuilt images preserve the exact stock `72,120`-byte DTB tail appended to `Image.gz` (`Image.gz-dtb`) and retain stock boot header fields.
- Private signing keys (`*.pem`, `*.key`) and personal certificates (`*.der`) are strictly kept local outside version control and are never published.
- **Current Verified Release Image:**
  - Filename: `boot_ksu_shivambiomed_signed.img`
  - Size: `8,623,154` bytes (`kernel=8,618,281`, `ramdisk=0`, `second=0`, `pagesize=2048`, `header_version=1`)
  - Partition limit: `16,777,216` bytes (fits with >8 MiB headroom)
  - SHA-256: `08e02a0edc7dfcf656ae0843ff2e404050695547b1fdba18db13ff150f7ffdc7`
- **Repack & Signing Tooling:**
  - Automated via [`scripts_tb7305x/build_and_sign.sh`](scripts_tb7305x/build_and_sign.sh) and [`scripts_tb7305x/sign_avb1.py`](scripts_tb7305x/sign_avb1.py).
  - Always verifies RSA-SHA256 signature (`Verified OK`) and refuses to overwrite stock image filenames (`boot.img`, `boot_stock.img`).

---

## 3. Compiler ABI & Stock Vendor Kernel Module Compatibility

- Compiled using **Android Clang 6.0.2 (`4691093`, r316199)** with GCC 4.9 binutils (`aarch64-linux-android-`) to match the stock kernel compiler ABI.
- Enforced `stock.config` ABI flags in `scripts_tb7305x/build_and_sign.sh`:
  - `CONFIG_CC_OPTIMIZE_FOR_SIZE=y`
  - `CONFIG_CC_STACKPROTECTOR=y`
  - `CONFIG_CC_STACKPROTECTOR_STRONG=y`
  - `CONFIG_MODVERSIONS=y`
  - `CONFIG_ARM64_MODULE_CMODEL_LARGE=y`
  - `CONFIG_ARM64_MODULE_PLTS=y`
  - `CONFIG_RELOCATABLE=y`
  - `CONFIG_RANDOMIZE_BASE=y`
  - `CONFIG_RANDOMIZE_MODULE_REGION_FULL=y`
  - `CONFIG_USB_NET_SMSC95XX=y`
  - `CONFIG_FIQ_DEBUGGER` disabled, `CONFIG_FIQ_WATCHDOG` disabled
- Resulting `vermagic`: `4.4.146+ SMP preempt mod_unload modversions aarch64` (identical to stock).
- Because the open-source tree predates `S000125_220209_ROW`, some `__kcrctab` symbol CRCs differ slightly from prebuilt vendor `.ko` modules. A minimal CRC-mismatch tolerance in `kernel/module.c` (`check_version()`, logging `pr_warn_once` while keeping `same_magic` checks intact) allows all **7 stock vendor modules** to load cleanly:
  1. `wlan_drv_gen2`
  2. `wmt_chrdev_wifi`
  3. `gps_drv`
  4. `fmradio_drv`
  5. `bt_drv`
  6. `wmt_drv`
  7. `fpsgo`

---

## 4. KernelSU Integration & Boot Stability Findings

- Integrated **KernelSU (`v0.9.5`)** via `drivers/kernelsu -> ../KernelSU/kernel` with `CONFIG_KSU=y`, `CONFIG_OVERLAY_FS=y`, and `CONFIG_KSU_DEBUG` disabled.
- **SELinux Enforcing Stability (`security/selinux/hooks.c`):**
  - Under Android 9 Pie with `Enforcing` SELinux and `MNT_NOSUID` mounts on `/data`, `check_nnp_nosuid()` blocks the `u:r:init:s0` → `u:r:su:s0` domain transition when executing `/data/adb/ksud`.
  - A narrowly scoped `#ifdef CONFIG_KSU` exception permits only that exact transition (`old_tsec->sid == u:r:init:s0`, `new_tsec->sid == u:r:su:s0`, `bprm->filename == "/data/adb/ksud"`, `!nnp && nosuid`).
  - Global SELinux remains **`Enforcing`**.
- **Runtime Verification:**
  - `su -c id`: `uid=0(root) gid=0(root) groups=0(root) context=u:r:su:s0`
  - `getenforce`: `Enforcing`
  - Wi-Fi, Bluetooth, GPS, FM Radio, and FPSGO vendor modules all loaded cleanly without kernel panics or bootloops.

---

## 5. Safe CPU & GPU OPP Table Research (Zero Overvolt)

All frequency tuning operates strictly within **stock voltages** (zero overvolting) using validated MediaTek `MT6739` / `MT8765` silicon OPP ceilings:

### CPU DVFS Table (`drivers/misc/mediatek/base/power/cpufreq_v2/src/mach/mt6739/mtk_cpufreq_opp_table.h`)

| OPP | Stock Frequency (KHz) | Tuned Frequency (KHz) | Voltage Notes |
| :---: | :---: | :---: | :--- |
| OPP0 (`LL_FY`) | `1274000` | **`1378000`** | Safe SB OPP1 ceiling, stock voltage |
| OPP1 (`LL_FY`) | `1235000` | **`1326000`** | Stock voltage |
| OPP2 (`LL_FY`) | `1196000` | **`1274000`** | Stock FY OPP0 freq/volt |
| OPP3–15 | `1170000` – `299000` | Unchanged | Stock |

Live `scaling_available_frequencies` verified on-device:
```
1378000 1326000 1274000 1170000 1105000 1053000 1001000 962000 910000 845000 702000 624000 546000 416000 338000 299000
```

### GPU DVFS Table (`drivers/misc/mediatek/base/power/mt6739/mtk_gpufreq.c`)

| OPP | Stock Frequency (KHz) | Tuned Frequency (KHz) | Live Voltage (`gpufreq_opp_dump`) |
| :---: | :---: | :---: | :---: |
| OPP0 | `450000` | **`482500`** | `115000` (1.150 V stock, matches MT6739TW OPP1) |
| OPP1 | `400000` | `400000` | `111875` (1.119 V) |
| OPP2 | `350000` | `350000` | `108750` (1.088 V) |
| OPP3 | `290000` | `290000` | `105000` (1.050 V) |

### Thermal & Power Observations
- No voltage increases were applied to either CPU or GPU rails.
- No GPU downclock was required after fixing the CMDQ/ISPSYS camera path; `482.5 MHz` operates stably alongside active ISP Pass 1/Pass 2 camera preview and capture.
- Observed idle/light-load battery temperature on-device remained low (`19.0°C`–`24.0°C` depending on ambient conditions).

---

## 6. Rear / Front Camera Sensor (`imgsensor` / `kd_camera_hw` / ISP) & CMDQ Fix

Camera bring-up on `TB-7305X` required resolving **two distinct subsystems**:

### 6.1 CMDQ Metadata-Op Ioctls (nr 20–24)
Stock `/vendor/lib64/libdpframework.so` (patched for CVE-2020-0069 in `S000125`) uses metadata-op ioctls instead of raw command buffers:
- `CMDQ_IOCTL_QUERY_USAGE_V2` (`nr 4`)
- `CMDQ_IOCTL_ASYNC_EXEC` (`nr 20`, 328-byte struct, `hJob` at `+0x40`)
- `CMDQ_IOCTL_ASYNC_WAIT` (`nr 21`, 48-byte struct)
- `CMDQ_IOCTL_ALLOC_READBACK_SLOTS` (`nr 22`)
- `CMDQ_IOCTL_FREE_READBACK_SLOTS` (`nr 23`)
- `CMDQ_IOCTL_READ_READBACK_SLOTS` (`nr 24`)

Verified `g_mdp_subsys_base[12]` mapping against the stock `S000125` kernel binary:

| Index | Physical Base | Subsystem |
| :---: | :---: | :--- |
| 0 | `0x14000000` | `MMSYS_CONFIG` |
| 1 | `0x14004000` | `MDP_RDMA0` |
| 2 | `0x14005000` | `MDP_RSZ0` |
| 3 | `0x14006000` | `MDP_RSZ1` |
| 4 | `0x14007000` | `MDP_WDMA` |
| 5 | `0x14008000` | `MDP_WROT0` |
| 6 | `0x14009000` | `MDP_TDSHP` |
| 7 | `0x1400d000` | `MDP_COLOR` |
| 8 | `0x14001000` | `MMSYS_MUTEX` |
| 9 | `0x15000000` | `IMGSYS` |
| 10 | `0x15004000` | `ISP` (`cam_a`) |
| 11 | `0x15007000` | `ISP` (`cam_d`) |

### 6.2 ISPSYS `0x1500xxxx` Black-Screen Root Cause & Fix
- **Symptom:** Camera app opened normally with ISP Pass 1 interrupts firing (`P1_SOF`/`P1_DON`), confirming CSI2 and sensor link activity, but preview and capture remained black.
- **Error Trace:**
  - `DpDriver: submit command block failed(-1), JobID: 0 14 Bad address`
  - `DpPathControl: wait stream path failed (-26)`
  - Subsequent frames: `DpChannel: source port is in locked state` / `startStream fail(-7)`
  - Kernel `dmesg`:
    - `[CMDQ][ERR]unrecognized subsys, physAddr:0x15007204`
    - `[CMDQ][ERR]REC: Unsupported memory base address 0x15007204`
- **Root Cause:** Entries `0–8` (`0x1400xxxx`) match `mmsys_config_base = <0x14000000 1 0xffff0000>` in `gce@10228000`, whereas entries `9–11` (`0x15000000`, `0x15004000`, `0x15007000`) do **not** match `imgsys_base = <0x15020000 4 0xffff0000>` in the MT6739/MT8765 DTS. Consequently, `cmdq_core_subsys_from_phys_addr(0x15007204)` returned `-1`, failing `cmdq_append_rw_s_command()` with `-EFAULT`.
- **Fix (`drivers/misc/mediatek/cmdq/v3/cmdq_core.c`):**
  ```c
  if (subsysID == -1) {
      /* MT6739/MT8765 ISPSYS/CAMSYS (0x15000000..0x1500ffff) is absent from DTS gce subsys table */
      if ((physAddr & 0xffff0000u) == 0x15000000u)
          subsysID = CMDQ_SPECIAL_SUBSYS_ADDR;
      /* if not supported physAddr is GCE base address, then tread as special address */
      else if ((physAddr & GCE_BASE_PA) == GCE_BASE_PA)
          subsysID = CMDQ_SPECIAL_SUBSYS_ADDR;
      else
          CMDQ_ERR("unrecognized subsys, physAddr:0x%08x\n", physAddr);
  }
  ```
  Returning `CMDQ_SPECIAL_SUBSYS_ADDR` instructs `cmdq_record.c` to encode ISP register accesses via `CMDQ_CODE_LOGIC` (`CMDQ_LOGIC_ASSIGN`) into `CMDQ_SPR_FOR_TEMP`, and polls via `CMDQ_SYNC_TOKEN_GPR_SET_4` + `CMDQ_DATA_REG_DEBUG`, resolving the failure cleanly without altering stock DTBs.

### 6.3 Camera Sensor Driver Support (`imgsensor` / `kd_camera_hw` / `gc5035mipi_raw`)
- **Configured Sensor Matrix (`arch/arm64/configs/mt8765_P_custom_defconfig`):**
  - Rear (`CONFIG_IMGSENSOR_MAIN`): `sp2509_mipi_raw`, `gc2375hmipi_raw`, **`gc5035mipi_raw`**
  - Front (`CONFIG_IMGSENSOR_SUB`): `sp2509front_mipi_raw`, `gc2375hmipi_front_raw`
  - `CONFIG_CUSTOM_KERNEL_IMGSENSOR`: `"sp2509_mipi_raw sp2509front_mipi_raw gc2375hmipi_raw gc5035mipi_raw gc2375hmipi_front_raw"`
  - EEPROM / Cal drivers: `BRCB032GWZ_3 GT24c32a cat24c16`
- **Added `gc5035mipi_raw` Sensor Integration (5 MP, 2-lane MIPI RAW, ID `0x5035`):**
  - Added driver sources under `drivers/misc/mediatek/imgsensor/src/mt6739/camera_project/mt8765_P/gc5035mipi_raw/` (`Makefile`, `gc5035mipi_Sensor.c`, `gc5035mipi_Sensor.h`) and compiled into `built-in.o`.
  - Registered `GC5035MIPI_SENSOR_ID` (`0x5035`) and `SENSOR_DRVNAME_GC5035MIPI_RAW` (`"gc5035mipi_raw"`) in `drivers/misc/mediatek/imgsensor/inc/kd_imgsensor.h`.
  - Registered `GC5035MIPI_RAW_SensorInit` in `drivers/misc/mediatek/imgsensor/src/common/v1/imgsensor_sensor_list.{c,h}`.
  - Added `SENSOR_FEATURE_GET_MIPI_PIXEL_RATE` and `SENSOR_FEATURE_GET_PIXEL_RATE` handling cases in `drivers/misc/mediatek/imgsensor/src/common/v1/imgsensor.c`.
  - Added exact power-up sequence in `drivers/misc/mediatek/imgsensor/src/mt6739/camera_project/mt8765_P/camera_hw/imgsensor_cfg_table.c`:
    - `SensorMCLK=High (0ms)` → `PDN=Low (0ms)` → `RST=Low (0ms)` → `DOVDD=1.8V (1ms)` → `DVDD=1.2V (1ms)` → `AVDD=2.8V (5ms)` → `RST=High (5ms)` → `PDN=High (5ms)`.
  - Power sequences verified for stock companion sensors as well:
    - `gc2375hmipi_raw` / `gc2375hmipi_front_raw`: `DOVDD=1.8V`, `DVDD=1.8V`, `AVDD=2.8V`
    - `sp2509_mipi_raw` / `sp2509front_mipi_raw`: `DOVDD=1.8V`, `AVDD=2.8V`

---

## 7. Build `#11` Verification Summary
- **Active Kernel Version:** `Linux version 4.4.146+ (Shivambiomed@TB7305X) (Android (4691093 based on r316199) clang version 6.0.2 ...) #11 SMP PREEMPT Fri Jan 1 10:13:47 UTC 2027`
- **Verified Boot Image:** `boot_ksu_shivambiomed_signed.img` (`8,623,154` bytes, SHA-256 `08e02a0edc7dfcf656ae0843ff2e404050695547b1fdba18db13ff150f7ffdc7`)
- **KernelSU Root:** `uid=0(root) gid=0(root) context=u:r:su:s0`
- **SELinux:** `Enforcing`
- **Vendor Modules:** All 7 loaded (`wlan_drv_gen2`, `wmt_chrdev_wifi`, `gps_drv`, `fmradio_drv`, `bt_drv`, `wmt_drv`, `fpsgo`)
- **CPU/GPU OPP Live Check:** CPU up to `1378000 KHz`, GPU up to `482500 KHz` @ `1.15 V`
- **Camera Subsystem:** CMDQ/ISPSYS `0x1500xxxx` fix active + `gc5035mipi_raw` / `gc2375hmipi` / `sp2509` support compiled in
- **Device Serial / Logs:** All personal/device identifiers redacted (`<REDACTED>`)
