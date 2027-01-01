#!/usr/bin/env python3
# Copyright (c) 2026-2027 Shivambiomed (Shivam Singh Bhardwaj / Shivam Kumar)
# Official Repository: https://github.com/shivambiomed/TB7305X-Shivambiomed-Kernel-Research
# License: All Rights Reserved (custom signing helper). Unauthorized re-upload or
#          redistribution without attribution is prohibited (anti-kanging policy).
"""Repack Image.gz-dtb into an Android boot.img (matching stock header) and AVB v1 sign it."""
import gzip
import hashlib
import os
import re
import struct
import subprocess
import sys
import tempfile


def align(x: int, p: int) -> int:
    return (x + p - 1) // p * p


def der_len(n: int) -> bytes:
    if n < 0x80:
        return bytes([n])
    b = n.to_bytes((n.bit_length() + 7) // 8, "big")
    return bytes([0x80 | len(b)]) + b


def der_tlv(tag: int, val: bytes) -> bytes:
    return bytes([tag]) + der_len(len(val)) + val


def der_int(n: int) -> bytes:
    if n == 0:
        b = b"\x00"
    else:
        b = n.to_bytes((n.bit_length() + 7) // 8, "big")
        if b[0] & 0x80:
            b = b"\x00" + b
    return der_tlv(0x02, b)


def der_seq(items: list) -> bytes:
    return der_tlv(0x30, b"".join(items))


def der_printable(s: str) -> bytes:
    return der_tlv(0x13, s.encode("ascii"))


def der_octet(b: bytes) -> bytes:
    return der_tlv(0x04, b)


def build_unsigned_boot_img(stock_boot: str, kernel_path: str):
    with open(stock_boot, "rb") as f:
        stock_hdr = bytearray(f.read(2048))
        f.seek(0)
        stock_all = f.read()

    magic, orig_ksize, kaddr, rsize, raddr, ssize, saddr, tags, page, hver, osver = struct.unpack(
        "<8s10I", stock_hdr[:48]
    )
    assert magic == b"ANDROID!", f"Bad stock magic: {magic!r}"
    assert rsize == 0 and ssize == 0, f"Unexpected ramdisk/second sizes: {rsize}, {ssize}"
    assert page == 2048, f"Unexpected page size: {page}"

    # Verify stock DTB at tail of stock kernel
    stock_kernel = stock_all[page : page + orig_ksize]
    stock_dtb_off = stock_kernel.rfind(b"\xd0\x0d\xfe\xed")
    assert stock_dtb_off != -1, "DTB magic not found in stock kernel"
    stock_dtb = stock_kernel[stock_dtb_off:]

    with open(kernel_path, "rb") as f:
        new_kernel = f.read()

    new_dtb_off = new_kernel.rfind(b"\xd0\x0d\xfe\xed")
    assert new_dtb_off != -1, "DTB magic not found in new Image.gz-dtb"
    new_dtb = new_kernel[new_dtb_off:]
    if new_dtb != stock_dtb:
        raise SystemExit(
            f"ERROR: DTB mismatch! new_dtb={len(new_dtb)} bytes, stock_dtb={len(stock_dtb)} bytes"
        )

    # Extract version/vermagic from compressed kernel
    raw_image = gzip.decompress(new_kernel[:new_dtb_off])
    ver_m = re.findall(rb"Linux version [^\x00\n]{10,180}", raw_image)
    vm_m = re.findall(rb"4\.4\.146[^\x00\n]{0,60}aarch64", raw_image)
    print(f"[INFO] Kernel raw size: {len(raw_image)} bytes, gz-dtb size: {len(new_kernel)} bytes")
    print(f"[INFO] DTB tail: {len(new_dtb)} bytes (IDENTICAL to stock)")
    print(f"[INFO] Linux version: {ver_m[0].decode('latin1') if ver_m else 'NOT FOUND'}")
    print(f"[INFO] Vermagic: {vm_m[0].decode('latin1') if vm_m else 'NOT FOUND'}")

    # Build boot image using exact stock header (only ksize updated)
    hdr = bytearray(stock_hdr)
    struct.pack_into("<I", hdr, 8, len(new_kernel))
    # Preserve boot image header version 1 (1648 bytes) and remaining zeros in page 0
    padded_kernel = new_kernel + b"\x00" * (align(len(new_kernel), page) - len(new_kernel))
    return bytes(hdr) + padded_kernel


def sign_avb1(unsigned_img: bytes, key_pem: str, cert_der: str, target: str = "/boot") -> bytes:
    with open(cert_der, "rb") as f:
        cert_bytes = f.read()

    # AlgorithmIdentifier: sha256WithRSAEncryption (1.2.840.113549.1.1.11) + NULL
    oid_sha256_rsa = bytes.fromhex("06092a864886f70d01010b0500")
    alg_id = der_seq([oid_sha256_rsa])
    auth_attr = der_seq([der_printable(target), der_int(len(unsigned_img))])

    with tempfile.TemporaryDirectory() as td:
        p_in = os.path.join(td, "to_sign.bin")
        p_sig = os.path.join(td, "sig.bin")
        with open(p_in, "wb") as f:
            f.write(unsigned_img)
            f.write(auth_attr)
        subprocess.run(
            ["openssl", "dgst", "-sha256", "-sign", key_pem, "-out", p_sig, p_in],
            check=True,
        )
        with open(p_sig, "rb") as f:
            raw_sig = f.read()
        assert len(raw_sig) == 256, f"Expected 256-byte RSA-2048 sig, got {len(raw_sig)}"

    boot_sig = der_seq([der_int(1), cert_bytes, alg_id, auth_attr, der_octet(raw_sig)])
    return unsigned_img + boot_sig


def verify_signed_img(path: str, cert_der: str) -> None:
    with open(path, "rb") as f:
        data = f.read()
    size = len(data)
    assert 5 * 1024 * 1024 < size < 16 * 1024 * 1024, f"Sanity check failed: size={size}"
    magic, ksize, kaddr, rsize, raddr, ssize, saddr, tags, page, hver, osver = struct.unpack(
        "<8s10I", data[:48]
    )
    assert magic == b"ANDROID!" and page == 2048
    u = page + align(ksize, page) + align(rsize, page) + align(ssize, page)
    unsigned_img = data[:u]
    sig_bytes = data[u:]

    # Verify DER length matches remaining bytes
    assert sig_bytes[0] == 0x30 and sig_bytes[1] == 0x82
    asn_len = 4 + (sig_bytes[2] << 8 | sig_bytes[3])
    assert asn_len == len(sig_bytes), f"ASN.1 length mismatch: {asn_len} vs {len(sig_bytes)}"

    boot_idx = sig_bytes.find(b"\x13\x05/boot")
    assert boot_idx != -1, "/boot target not found in signature"
    auth_start = boot_idx - 2
    auth_len = 2 + sig_bytes[auth_start + 1]
    auth_attr = sig_bytes[auth_start : auth_start + auth_len]

    oct_idx = sig_bytes.rfind(b"\x04\x82\x01\x00")
    assert oct_idx != -1 and (len(sig_bytes) - oct_idx - 4) == 256
    raw_sig = sig_bytes[oct_idx + 4 :]

    with tempfile.TemporaryDirectory() as td:
        p_data = os.path.join(td, "data.bin")
        p_rsig = os.path.join(td, "rsig.bin")
        p_pub = os.path.join(td, "pub.pem")
        open(p_data, "wb").write(unsigned_img + auth_attr)
        open(p_rsig, "wb").write(raw_sig)
        pub = subprocess.check_output(
            ["openssl", "x509", "-in", cert_der, "-inform", "DER", "-pubkey", "-noout"]
        )
        open(p_pub, "wb").write(pub)
        res = subprocess.run(
            ["openssl", "dgst", "-sha256", "-verify", p_pub, "-signature", p_rsig, p_data],
            capture_output=True,
            text=True,
            check=True,
        )
        assert "Verified OK" in res.stdout, f"Signature verification failed: {res.stdout}"

    sha256 = hashlib.sha256(data).hexdigest()
    print(f"[VERIFIED] {path}")
    print(f"[VERIFIED] total={size} bytes (unsigned={u}, avb1_sig={len(sig_bytes)}, limit=16777216)")
    print(f"[VERIFIED] AVB v1 RSA-SHA256: {res.stdout.strip()}")
    print(f"[VERIFIED] SHA256: {sha256}")


def main():
    if len(sys.argv) != 5:
        print(f"Usage: {sys.argv[0]} <stock_boot.img> <Image.gz-dtb> <key.pem> <cert.der> (use 5 args: + out.img)")
        sys.exit(2)


if __name__ == "__main__":
    if len(sys.argv) != 6:
        print(f"Usage: {sys.argv[0]} <stock_boot.img> <Image.gz-dtb> <key.pem> <cert.der> <out_signed.img>")
        sys.exit(2)
    stock_boot, kernel_path, key_pem, cert_der, out_path = sys.argv[1:6]
    assert os.path.abspath(out_path) != os.path.abspath(stock_boot), "REFUSING to overwrite stock boot.img!"
    unsigned_img = build_unsigned_boot_img(stock_boot, kernel_path)
    signed_img = sign_avb1(unsigned_img, key_pem, cert_der, "/boot")
    with open(out_path, "wb") as f:
        f.write(signed_img)
    verify_signed_img(out_path, cert_der)
