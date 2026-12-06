#!/usr/bin/env python3
"""Read-only report of item selection and input routines from a local MH4U update."""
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
import version_map

# USA v1.3.0 reference addresses from upstream hooks.cpp and symbols.txt.
# These are investigation windows, not confirmed function boundaries.
WINDOWS = (
    ("Hunter item bar handler", 0x00B15394, 0x00B15B94),
    ("Touch item bar handler", 0x00BA6B38, 0x00BA6F38),
    ("Find next occupied item slot", 0x00B31FA4, 0x00B322A4),
    ("Hunter input copy", 0x00B1CE88, 0x00B1D188),
    ("sMhPad update", 0x00694C98, 0x0069522C),
)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("update", type=Path)
    parser.add_argument("-o", "--output", type=Path, default=Path("item-bar-report.txt"))
    args = parser.parse_args()
    if args.output.exists():
        parser.error("Output already exists; choose a different -o filename.")
    try:
        from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM, CS_MODE_LITTLE_ENDIAN
        from capstone.arm import ARM_OP_MEM, ARM_REG_PC
    except ImportError:
        parser.error("Install Capstone: python -m pip install capstone")
    with tempfile.TemporaryDirectory(prefix="mh4u-item-probe-") as directory:
        extract_ncch.extract(str(args.update), directory)
        folder = Path(directory)
        header = exheader.parse((folder / "exheader.bin").read_bytes())
        code = codebin2elf.load_code(header, (folder / "code.bin").read_bytes())
    version = game_version.by_code(code, game_version.load_versions())
    if not version or version.get("key") not in {"usa_v130", "eur_v110"}:
        parser.error("Expected USA v1.3.0 or EUR v1.1.0; unknown/unsupported code.")
    base = header.text.address
    shifts = (version_map.Shifts.load(str(ROOT / "mh4n" / version["shifts"]))
              if version.get("shifts") else None)
    dis = Cs(CS_ARCH_ARM, CS_MODE_ARM | CS_MODE_LITTLE_ENDIAN)
    dis.detail = True
    lines = [f"Version: {version['name']}",
             f"Code SHA-1: {hashlib.sha1(code).hexdigest()}",
             f"Text base: 0x{base:08X}",
             "Candidate windows; data/literal pools may appear among instructions."]
    for name, start, end in WINDOWS:
        mapped = [shifts.translate(a) if shifts else a for a in range(start, end, 4)]
        lines += ["", f"=== {name} (USA 0x{start:08X}) ==="]
        if any(a is None for a in mapped) or any(
            a != mapped[0] + i*4 for i, a in enumerate(mapped)
        ):
            lines.append("Skipped: noncontiguous regional mapping.")
            continue
        lo, hi = mapped[0], mapped[-1]+4
        if not (base <= lo < hi <= base + header.text.size and hi-base <= len(code)):
            lines.append("Skipped: outside text.")
            continue
        for address in range(lo, hi, 4):
            raw = code[address-base:address-base+4]
            insn = next(dis.disasm(raw, address), None)
            if insn is None:
                lines.append(f"{address:08X}  {raw.hex()}  .word 0x{int.from_bytes(raw, 'little'):08X}")
                continue
            note = ""
            if insn.mnemonic.startswith("ldr"):
                for op in insn.operands:
                    if op.type == ARM_OP_MEM and op.mem.base == ARM_REG_PC and not op.mem.index:
                        literal = address + 8 + op.mem.disp
                        if base <= literal <= base + len(code) - 4:
                            value = struct.unpack_from("<I", code, literal-base)[0]
                            note = f" ; literal @{literal:08X} = {value:08X}"
            lines.append(f"{address:08X}  {raw.hex()}  {insn.mnemonic:<9} {insn.op_str}{note}")
    with args.output.open("x", encoding="utf-8") as f:
        f.write("\n".join(lines)+"\n")
    print(f"Detected {version['name']}. Report: {args.output.resolve()}")
    print("No game files or settings modified.")


if __name__ == "__main__":
    main()
