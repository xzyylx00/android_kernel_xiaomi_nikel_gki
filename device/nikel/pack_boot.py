#!/usr/bin/env python3
"""Pack a first-stage nikel boot.img using the old MTK/Android v0 header.

Layout:
  kernel  = Image.gz + appended mt6797-nikel.dtb
  ramdisk = initramfs cpio.gz (vendor files are inside it)
  second  = empty

The header parameters (page size, load addresses, name, cmdline) are cloned
from the known-good 3.18 image so the old LK accepts the image.  The kernel
uses CONFIG_CMDLINE_FORCE, so the cloned cmdline is not what Linux sees.
"""
import hashlib
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
REF = ROOT / "backup" / "boot-known-good-3.18.img"
PAGE = 2048
ID_OFF = 576
ID_LEN = 32


def read_header(path):
    d = path.read_bytes()[:1632]
    if d[:8] != b"ANDROID!":
        raise SystemExit(f"{path}: not an Android boot image")
    return bytearray(d)


def compute_id(kernel, ramdisk, second):
    h = hashlib.sha1()
    h.update(kernel)
    h.update(ramdisk)
    h.update(second)
    h.update(struct.pack("<III", len(kernel), len(ramdisk), len(second)))
    return h.digest()


def build(hdr, kernel, ramdisk, second=b""):
    struct.pack_into("<I", hdr, 8, len(kernel))
    struct.pack_into("<I", hdr, 16, len(ramdisk))
    struct.pack_into("<I", hdr, 24, len(second))
    digest = compute_id(kernel, ramdisk, second)
    hdr[ID_OFF:ID_OFF + ID_LEN] = digest + b"\0" * (ID_LEN - len(digest))
    out = bytearray(hdr)
    if len(out) % PAGE:
        out += b"\0" * (PAGE - len(out) % PAGE)
    for sec in (kernel, ramdisk, second):
        out += sec
        if len(sec) % PAGE:
            out += b"\0" * (PAGE - len(sec) % PAGE)
    return bytes(out)


def main():
    if len(sys.argv) not in (4, 5):
        raise SystemExit("usage: pack_boot.py <Image.gz> <dtb> <out.img> [ramdisk]")

    image = Path(sys.argv[1]).read_bytes()
    dtb = Path(sys.argv[2]).read_bytes()
    ramdisk_path = Path(sys.argv[4]) if len(sys.argv) == 5 else (
        ROOT / "device" / "nikel" / "ramdisk.cpio.gz")
    ramdisk = ramdisk_path.read_bytes()
    kernel = image + dtb

    hdr = read_header(REF)
    img = build(hdr, kernel, ramdisk)
    out = Path(sys.argv[3])
    out.write_bytes(img)

    print(f"wrote {out}: {len(img)} bytes")
    print(f"  kernel Image.gz={len(image)} dtb={len(dtb)} total={len(kernel)}")
    print(f"  ramdisk={len(ramdisk)}")
    print(f"  page={PAGE} header_version=0")
    print(f"  cmdline={hdr[64:64+512].split(bytes([0]))[0]!r}")


if __name__ == "__main__":
    main()
