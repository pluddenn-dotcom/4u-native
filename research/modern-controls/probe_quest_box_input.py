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
    parser.add_argument("-o", "--output", type=Path, default=Path("quest-box-input.txt"))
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

    # Derive the index from the contiguous absolute-pointer jump table.
    # The preceding selector is included to establish any bias or mode.
    table_entry = 0x00B129BC
    table = table_entry
    while table > table_entry-0x1000 and 0x00B12000 <= word(table-4) < 0x00B16000 and word(table-4)%4 == 0:
        table -= 4
    indices = [(table_entry-table)//4, (table_entry-table)//4+1]
    lines += ["", f"Candidate table base: {table:08X}",
              f"Candidate indices: {indices} ({[hex(x) for x in indices]})",
              "=== Selector and beginning of table ==="]
    dump(table-0x90,table+0x30)
    # Collect direct branches to common action transition functions,
    # including wrappers, and filter for nearby immediate action IDs.
    transitions = {0x00B1C6F0,0x00B23C98,0x00B23CC0,0x00B1D7B4,0x00B402F0}
    ids = set(indices)
    # The separate mode's chest entry is index 28; include as a candidate.
    ids.add(28)
    def branch_target(at,w):
        if w>>28 == 15 or w&0x0e000000 != 0x0a000000:
            return None
        imm=w&0xffffff
        if imm&0x800000:
            imm-=0x1000000
        return at+8+imm*4
    def mov_imm(w):
        if w>>28 == 15 or w&0x0fef0000 != 0x03a00000:
            return None
        reg=(w>>12)&15
        value=w&255
        rot=((w>>8)&15)*2
        value=((value>>rot)|(value<<(32-rot)))&0xffffffff if rot else value
        return reg,value
    lines += ["", "=== Action transition calls with candidate action IDs ==="]
    candidates=[]
    for i,(w,) in enumerate(struct.iter_unpack("<I",code[:size])):
        at=base+i*4
        target=branch_target(at,w)
        if target not in transitions:
            continue
        evidence=[]
        for addr in range(max(base,at-0x40),at,4):
            m=mov_imm(word(addr))
            if m and m[0]==2 and m[1] in ids:
                evidence.append((addr,m[1]))
        if evidence:
            candidates.append((at,target,evidence))
    lines.append(f"{len(candidates)} candidates; instruction proximity is not proof of data flow.")
    for at,target,evidence in candidates[:150]:
        lines += ["",f"Call or tail branch {at:08X} -> {target:08X}; nearby r2 loads: {evidence}"]
        dump(at-0xc0,at+0x24)
    if len(candidates)>150:
        lines.append("Additional candidates omitted.")
    lines += ["", "=== Action state writer ==="]
    dump(0x00B1C6F0,0x00B1C870)
    lines += ["", "=== Other action selector and table ==="]
    dump(0x00B66A50,0x00B66B40)
    with args.output.open("x", encoding="utf-8") as f:
        f.write("\n".join(lines)+"\n")
    print(f"Report: {args.output.resolve()}; no game files modified.")

if __name__ == "__main__":
    main()
