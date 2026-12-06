#!/usr/bin/env python3
"""Locate quest supply/delivery-box request sites in the local EUR v1.1.0 game code.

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
    parser.add_argument("-o", "--output", type=Path, default=Path("quest-box-report.txt"))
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
    hits = {offset: [] for offset in OFFSETS}
    for i, (word,) in enumerate(struct.iter_unpack("<I", code[:size])):
        # Immediate, positive, pre-indexed ARM STRB, with no writeback.
        if word >> 28 != 15 and (word & 0x0ff00000) == 0x05c00000:
            offset = word & 0xfff
            if offset in hits:
                hits[offset].append(i * 4)
    for offset, label in OFFSETS.items():
        matches = hits[offset]
        lines += ["", f"=== {label} +0x{offset:X}: {len(matches)} candidate stores ==="]
        for pos in matches:
            lines += ["", f"--- candidate {base+pos:08X} ---"]
            for at in range(max(0,pos-0x80),min(size,pos+0x44),4):
                raw = code[at:at+4]
                ins = next(dis.disasm(raw,base+at),None)
                mark = ">>" if at == pos else "  "
                if ins:
                    lines.append(f"{mark} {ins.address:08X} {raw.hex()} {ins.mnemonic:<9} {ins.op_str}")
                else:
                    lines.append(f"{mark} {base+at:08X} {raw.hex()} .word")
    with args.output.open("x", encoding="utf-8") as f:
        f.write("\n".join(lines)+"\n")
    print(f"Report: {args.output.resolve()}; no game files modified.")

if __name__ == "__main__":
    main()
