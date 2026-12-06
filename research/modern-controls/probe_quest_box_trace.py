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
    parser.add_argument("-o", "--output", type=Path, default=Path("quest-box-trace.txt"))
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

    # The first report found that the same action routine sets either request.
    site = 0x00B591D4
    # Look backward for ARM push including LR; treat as candidates, not proof.
    starts = [a for a in range(site-0x600, site, 4)
              if word(a) & 0xFFFF4000 == 0xE92D4000]
    lines += ["", "=== Box action and surrounding code ===",
              "Candidate prologues: " + ", ".join(f"{a:08X}" for a in starts)]
    dump(site-0x500, site+0x150)
    targets = set(starts[-3:])
    lines += ["", "=== Direct branches and stored pointers to candidate prologues ==="]
    refs = []
    for i, (w,) in enumerate(struct.iter_unpack("<I", code[:len(code)&~3])):
        at = base+i*4
        if w in targets:
            lines.append(f"Pointer @{at:08X} -> {w:08X}")
            if i >= 16 and i+20 <= len(code):
                lines.append("  neighboring words: " + " ".join(
                    f"{word(a):08X}" for a in range(at-16,at+20,4)))
        if i >= size or w >> 28 == 15 or w & 0x0E000000 != 0x0A000000:
            continue
        imm = w & 0xFFFFFF
        if imm & 0x800000:
            imm -= 0x1000000
        target = at+8+imm*4
        if target in targets:
            refs.append((at,target))
    for at,target in refs[:80]:
        lines += ["", f"Branch @{at:08X} -> {target:08X}"]
        dump(at-0x50,at+0x34)
    if len(refs)>80:
        lines.append(f"Truncated {len(refs)-80} additional direct branches.")
    lines += ["", "=== HUD box request consumer ==="]
    dump(0x00B82760,0x00B82880)
    lines += ["", "=== Local hunter lookup ==="]
    dump(0x00AF79A4,0x00AF7A44)
    with args.output.open("x", encoding="utf-8") as f:
        f.write("\n".join(lines)+"\n")
    print(f"Report: {args.output.resolve()}; no game files modified.")

if __name__ == "__main__":
    main()
