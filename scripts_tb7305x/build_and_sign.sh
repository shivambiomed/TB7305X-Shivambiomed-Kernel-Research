#!/usr/bin/env bash
# Copyright (c) 2026-2027 Shivambiomed (Shivam Singh Bhardwaj / Shivam Kumar)
# Official Repository: https://github.com/shivambiomed/TB7305X-Shivambiomed-Kernel-Research
# License: All Rights Reserved (custom build script). Unauthorized re-upload or
#          redistribution without attribution is prohibited (anti-kanging policy).
set -euo pipefail

# Usage:
#   ./scripts_tb7305x/build_and_sign.sh <toolchain: gcc49|clang> <out_name> [options]
#
# Environment overrides (set to match your local toolchain & signing setup):
#   KDIR       Kernel source directory (default: current directory / repo root)
#   RDIR       Local repack directory containing stock boot.img, key.pem, cert.der (default: ./repack)
#   OUT_DIR    Destination directory for the signed boot image (default: ./release_out)
#   CLANG_DIR  Path to Android Clang 6.0.2 (4691093) toolchain directory
#   GCC_DIR    Path to aarch64-linux-android-4.9 toolchain directory
#
# Options:
#   --ksu                 Enable CONFIG_OVERLAY_FS=y and CONFIG_KSU=y
#   --stock-abi           Apply stock.config ABI flags (default: enabled)
#   --no-stock-abi        Skip stock.config ABI flag overrides
#   --allow-crc-mismatch  Permit vendor module __kcrctab CRC mismatch acceptance
#   --clean               Force clean out/ directory before building
#   --no-build            Skip make, repack/sign existing out/arch/arm64/boot/Image.gz-dtb

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

TOOLCHAIN="${1:-clang}"
OUT_NAME="${2:-boot_ksu_shivambiomed_signed.img}"
shift 2 || true

ENABLE_KSU=0
STOCK_ABI=1
ALLOW_CRC_MISMATCH=0
DO_CLEAN=0
DO_BUILD=1

for arg in "$@"; do
  case "$arg" in
    --ksu) ENABLE_KSU=1 ;;
    --no-stock-abi) STOCK_ABI=0 ;;
    --stock-abi) STOCK_ABI=1 ;;
    --allow-crc-mismatch) ALLOW_CRC_MISMATCH=1 ;;
    --clean) DO_CLEAN=1 ;;
    --no-build) DO_BUILD=0 ;;
    *) echo "Unknown arg: $arg" >&2; exit 2 ;;
  esac
done

KDIR="${KDIR:-$REPO_ROOT}"
RDIR="${RDIR:-$REPO_ROOT/repack}"
OUT_DIR="${OUT_DIR:-$REPO_ROOT/release_out}"
CLANG_DIR="${CLANG_DIR:-}"
GCC_DIR="${GCC_DIR:-}"

STOCK_BOOT="$RDIR/boot.img"
KEY_PEM="$RDIR/key.pem"
CERT_DER="$RDIR/cert.der"
FINAL_OUT="$OUT_DIR/$OUT_NAME"

# Safety check: never overwrite stock boot image names
if [[ "$OUT_NAME" == "boot.img" || "$OUT_NAME" == "boot_stock.img" ]]; then
  echo "REFUSING to overwrite stock boot image name: $OUT_NAME" >&2
  exit 1
fi

if [[ ! -f "$STOCK_BOOT" || ! -f "$KEY_PEM" || ! -f "$CERT_DER" ]]; then
  echo "Missing stock boot.img, key.pem, or cert.der in RDIR=$RDIR" >&2
  exit 1
fi

cd "$KDIR"

# Verify kernel/module.c matches requested CRC mode
if [[ "$ALLOW_CRC_MISMATCH" -eq 0 ]] && grep -qE "ksu_mod_fix|ksu_magic_fix|accepting ABI-mismatched CRC" kernel/module.c; then
  echo "ERROR: CRC override present in kernel/module.c without --allow-crc-mismatch!" >&2
  exit 1
fi

if [[ "$DO_BUILD" -eq 1 ]]; then
  if [[ "$DO_CLEAN" -eq 1 ]]; then
    echo "[BUILD] Cleaning out/ ..."
    rm -rf out
  fi
  mkdir -p out

  MAKE_ARGS=(O=out ARCH=arm64)
  export KBUILD_BUILD_USER="${KBUILD_BUILD_USER:-Shivambiomed}"
  export KBUILD_BUILD_HOST="${KBUILD_BUILD_HOST:-TB7305X}"

  if [[ -n "$GCC_DIR" ]]; then
    export PATH="$GCC_DIR/bin:$PATH"
  fi
  if [[ "$TOOLCHAIN" == "gcc49" ]]; then
    MAKE_ARGS+=(CROSS_COMPILE=aarch64-linux-android-)
    echo "[BUILD] Toolchain: GCC 4.9 ($(aarch64-linux-android-gcc --version | head -n 1))"
  elif [[ "$TOOLCHAIN" == "clang" ]]; then
    if [[ -n "$CLANG_DIR" ]]; then
      export PATH="$CLANG_DIR/bin:$PATH"
    fi
    MAKE_ARGS+=(
      CC=clang
      CLANG_TRIPLE=aarch64-linux-gnu-
      CROSS_COMPILE=aarch64-linux-android-
    )
    echo "[BUILD] Toolchain: Clang ($(clang --version | head -n 1))"
  else
    echo "Unknown toolchain: $TOOLCHAIN" >&2
    exit 2
  fi

  echo "[BUILD] Configuring mt8765_P_custom_defconfig ..."
  make "${MAKE_ARGS[@]}" mt8765_P_custom_defconfig

  if [[ "$STOCK_ABI" -eq 1 ]]; then
    echo "[BUILD] Enforcing stock.config ABI flags ..."
    ./scripts/config --file out/.config \
      --disable CC_OPTIMIZE_FOR_PERFORMANCE \
      --enable CC_OPTIMIZE_FOR_SIZE \
      --disable CC_STACKPROTECTOR_NONE \
      --disable CC_STACKPROTECTOR_REGULAR \
      --enable CC_STACKPROTECTOR \
      --enable CC_STACKPROTECTOR_STRONG \
      --enable MODVERSIONS \
      --enable ARM64_MODULE_CMODEL_LARGE \
      --enable ARM64_MODULE_PLTS \
      --enable RELOCATABLE \
      --enable RANDOMIZE_BASE \
      --enable RANDOMIZE_MODULE_REGION_FULL \
      --enable USB_NET_SMSC95XX \
      --disable FIQ_DEBUGGER \
      --disable FIQ_WATCHDOG
  fi

  if [[ "$ENABLE_KSU" -eq 1 ]]; then
    echo "[BUILD] Enabling CONFIG_OVERLAY_FS=y and CONFIG_KSU=y ..."
    ./scripts/config --file out/.config \
      --enable OVERLAY_FS \
      --enable KSU \
      --disable KSU_DEBUG
  else
    echo "[BUILD] Ensuring CONFIG_KSU is disabled (baseline) ..."
    ./scripts/config --file out/.config \
      --disable KSU \
      --disable OVERLAY_FS
  fi

  make "${MAKE_ARGS[@]}" olddefconfig

  echo "[BUILD] Effective ABI/KSU config:"
  grep -E '^(CONFIG_CC_OPTIMIZE_|CONFIG_CC_STACKPROTECTOR|CONFIG_MODVERSIONS|CONFIG_ARM64_MODULE_|CONFIG_RELOCATABLE|CONFIG_RANDOMIZE_|CONFIG_OVERLAY_FS|CONFIG_KSU|CONFIG_LOCALVERSION)' out/.config || true

  echo "[BUILD] Compiling Image.gz-dtb with -j$(nproc) ..."
  make "${MAKE_ARGS[@]}" -j"$(nproc)" Image.gz-dtb
fi

IMG_GZ_DTB="$KDIR/out/arch/arm64/boot/Image.gz-dtb"
if [[ ! -f "$IMG_GZ_DTB" ]]; then
  echo "ERROR: Missing $IMG_GZ_DTB" >&2
  exit 1
fi

mkdir -p "$OUT_DIR"
echo "[SIGN] Repacking and AVB v1 signing -> $FINAL_OUT"
python3 "$SCRIPT_DIR/sign_avb1.py" "$STOCK_BOOT" "$IMG_GZ_DTB" "$KEY_PEM" "$CERT_DER" "$FINAL_OUT"

echo "[DONE] Verified signed image written to $FINAL_OUT"
ls -lh "$FINAL_OUT"
