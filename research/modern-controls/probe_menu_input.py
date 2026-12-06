#!/usr/bin/env python3
"""Local, read-only investigation of MH4U's menu input routine.

Run against your own decrypted USA v1.3.0 or EUR v1.1.0 update CIA. No game files are
committed or distributed; the extracted files are kept in a temporary
directory and removed after use. The report stays local.
"""
import argparse
import hashlib
from pathlib import Path
import sys
import struct
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "mh4n" / "tools"))

import codebin2elf
import exheader
import extract_ncch
import game_version
import version_map


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("update", type=Path)
    parser.add_argument("-o", "--output", type=Path, default=Path("menu-input-report.txt"))
    args = parser.parse_args()
    try:
        from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM, CS_MODE_LITTLE_ENDIAN
    except ImportError:
        parser.error("Install Capstone first: python -m pip install capstone")

    with tempfile.TemporaryDirectory(prefix="mh4u-menu-probe-") as directory:
        extract_ncch.extract(str(args.update), directory)
        folder = Path(directory)
        header = exheader.parse((folder / "exheader.bin").read_bytes())
        code = codebin2elf.load_code(header, (folder / "code.bin").read_bytes())

    version = game_version.by_code(code, game_version.load_versions())
    if not version or version.get("key") not in {"usa_v130", "eur_v110"}:
        name = version.get("name", "unknown") if version else "unknown"
        parser.error(f"Probe supports USA v1.3.0 and EUR v1.1.0; detected {name}. No patch applied.")

    base = header.text.address
    start, end = 0x006949A0, 0x00694C98
    if version.get("shifts"):
        shifts = version_map.Shifts.load(str(ROOT / "mh4n" / version["shifts"]))
        # Require the entire candidate window to map with one constant shift.
        mapped = [shifts.translate(a) for a in range(start, end + 1, 4)]
        if any(a is None for a in mapped) or any(
            a != mapped[0] + i * 4 for i, a in enumerate(mapped)
        ):
            parser.error("Menu input window has no contiguous regional mapping.")
        start, end = mapped[0], mapped[-1]
    if not (base <= start < end <= base + header.text.size):
        parser.error("Menu routine is outside the expected text segment.")

    dis = Cs(CS_ARCH_ARM, CS_MODE_ARM | CS_MODE_LITTLE_ENDIAN)
    dis.skipdata = True
    lines = [
        f"Version: {version['name']}",
        f"Code SHA-1: {hashlib.sha1(code).hexdigest()}",
        f"Text base: 0x{base:08X}",
        f"Menu input window: 0x{start:08X}..0x{end:08X} (exclusive)",
        "Candidate window from upstream symbols; not an established function boundary.",
        "",
    ]
    for insn in dis.disasm(code[start-base:end-base], start):
        lines.append(f"{insn.address:08X}  {insn.mnemonic:<9} {insn.op_str}")
    # The first PC-relative LDR in updateMenuInput loads a table pointer.
    # Its literal is at start+0x2a4 in the verified USA/EUR layouts.
    def words(address, count):
        offset = address - base
        if not (0 <= offset <= len(code) - 4 * count):
            raise ValueError(f"Address outside initialized game image: 0x{address:08X}")
        return struct.unpack_from("<" + "I" * count, code, offset)

    literal = start + 0x2a4
    menu_table, context_ptr, second_table = words(literal, 3)
    lines += [
        "",
        "MENU TABLE DATA (not instructions)",
        f"Literal at 0x{literal:08X}: menu table=0x{menu_table:08X}",
        f"Context pointer=0x{context_ptr:08X}, second table=0x{second_table:08X}",
        "row  source_record_address  source_word0  source_mask  output_record_address  index  output_mask",
    ]
    for i in range(18):
        src = menu_table + 8 * i
        dst = menu_table + 0x90 + 8 * i
        word0, mask = words(src, 2)
        index, output = words(dst, 2)
        lines.append(f"{i:02}   {src:08X}  {word0:08X}  {mask:08X}  {dst:08X}  {index:08X}  {output:08X}")

    # Upstream symbols locate the gameplay mapping. EUR's data layout is
    # identical, but use the regional translation when present.
    gameplay_table = 0x00FB8260
    if version.get("shifts"):
        gameplay_table = shifts.translate(gameplay_table)
    if gameplay_table is None:
        parser.error("Gameplay mapping address unavailable.")
    masks = words(gameplay_table, 16)
    action_offset = gameplay_table + 0x40 - base
    if not (0 <= action_offset <= len(code) - 32):
        parser.error("Gameplay action table is outside the game image.")
    actions = struct.unpack_from("<16H", code, action_offset)
    lines += ["", f"GAMEPLAY MAP at 0x{gameplay_table:08X}", "row  input_mask  action_mask"]
    for i, (mask, action) in enumerate(zip(masks, actions)):
        lines.append(f"{i:02}   {mask:08X}  {action:04X}")

    if args.output.exists():
        parser.error(f"Output already exists: {args.output}. Choose a new -o path.")
    args.output.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Detected {version['name']}. Local report: {args.output.resolve()}")
    print("No game files or installed game settings were changed.")


if __name__ == "__main__":
    main()
