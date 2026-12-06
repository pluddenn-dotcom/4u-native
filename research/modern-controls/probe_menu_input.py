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
    if args.output.exists():
        parser.error(f"Output already exists: {args.output}. Choose a new -o path.")
    args.output.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Detected {version['name']}. Local report: {args.output.resolve()}")
    print("No game files or installed game settings were changed.")


if __name__ == "__main__":
    main()
