#!/usr/bin/env python3
"""Trace the quest-box action and references in local EUR v1.1.0 code.

Read-only: no patch, no memory writes, no game assets committed.
"""
import argparse
import hashlib
from pathlib import Path
import struct
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "mh4n" / "tools"))
import codebin2elf
import exheader
import extract_ncch
import game_version

# Known request byte offsets documented by 4UNative's hooks.cpp.
# A matching instruction alone is not proof of the identity of its base object.
OFFSETS = {0x9dc: "quest supply request", 0x9de: "quest delivery request",
           0x1be: "HUD supply request", 0x1c5: "HUD delivery request"}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("update", type=Path)
    parser.add_argument("-o", "--output", type=Path, default=Path("quest-box-dispatch.txt"))
    args = parser.parse_args()
    if args.output.exists():
        parser.error("Output already exists; choose another -o path.")
    from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM, CS_MODE_LITTLE_ENDIAN
    with tempfile.TemporaryDirectory(prefix="mh4u-box-probe-") as directory:
        extract_ncch.extract(str(args.update), directory)
        folder = Path(directory)
        header = exheader.parse((folder / "exheader.bin").read_bytes())
        code = codebin2elf.load_code(header, (folder / "code.bin").read_bytes())
    sha = hashlib.sha1(code).hexdigest()
    if sha != "0a927cb1a59d90c8c806fed091b3755cd518b3f8":
        parser.error("Expected the verified EUR v1.1.0 code image.")
    base = header.text.address
    size = min(header.text.size, len(code)) & ~3
    dis = Cs(CS_ARCH_ARM, CS_MODE_ARM | CS_MODE_LITTLE_ENDIAN)
    lines = [f"Code SHA-1: {sha}", f"Text base: {base:08X}",
             "Candidate byte stores; base object and function boundaries not confirmed."]
    def word(address):
        return struct.unpack_from("<I", code, address-base)[0]

    def dump(lo, hi):
        for at in range(max(base, lo), min(base+size, hi), 4):
            raw = code[at-base:at-base+4]
            ins = next(dis.disasm(raw, at), None)
            if ins:
                lines.append(f"{at:08X} {raw.hex()} {ins.mnemonic:<9} {ins.op_str}")
            else:
                lines.append(f"{at:08X} {raw.hex()} .word")

    # Action-dispatch case labels, not the action update routine itself.
    cases = {0x00B1403C, 0x00B14054, 0x00B66F4C}
    lines += ["", "=== Action dispatcher context ==="]
    dump(0x00B12D00, 0x00B13180)
    dump(0x00B13B00, 0x00B14100)
    dump(0x00B66B00, 0x00B67000)
    lines += ["", "=== Absolute references to chest action cases ==="]
    for i, (w,) in enumerate(struct.iter_unpack("<I", code[:len(code)&~3])):
        at = base+i*4
        if w in cases:
            lines.append(f"Pointer @{at:08X} -> {w:08X}")
            for addr in range(max(base,at-0x80),min(base+len(code)-3,at+0x84),4):
                lines.append(f"{addr:08X}  {word(addr):08X}")
    lines += ["", "=== Candidate input and action transition helpers ==="]
    dump(0x00B24634, 0x00B248CC)
    dump(0x00B23C98, 0x00B23E98)
    dump(0x00B1D7B4, 0x00B1D9B4)
    lines += ["", "=== References to the table of action cases (PC-relative loads) ==="]
    # ARM LDR with PC as base and an immediate displacement; show the
    # loaded literal when it points into either action dispatch region.
    for i,(w,) in enumerate(struct.iter_unpack("<I",code[:size])):
        if w >> 28 == 15 or w & 0x0F7F0000 != 0x051F0000:
            continue
        at=base+i*4
        loc=at+8+((w&0xfff) if w&0x800000 else -(w&0xfff))
        if not base <= loc <= base+len(code)-4:
            continue
        val=word(loc)
        if 0x00B12D00 <= val < 0x00B14100 or 0x00B66B00 <= val < 0x00B67000:
            lines.append(f"LDR @{at:08X} literal @{loc:08X} -> {val:08X}")
    with args.output.open("x", encoding="utf-8") as f:
        f.write("\n".join(lines)+"\n")
    print(f"Report: {args.output.resolve()}; no game files modified.")

if __name__ == "__main__":
    main()
