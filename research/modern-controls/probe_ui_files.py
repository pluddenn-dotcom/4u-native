#!/usr/bin/env python3
"""List candidate UI archives in a local MH4U RomFS or decrypted game dump.
Only filenames and sizes are printed; no game assets are extracted.
"""
import argparse
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "mh4n" / "tools"))
from romfs_image import RomFs, romfs_offset

END = 0xFFFFFFFF
KEYWORDS = ("resident", "gui", "font", "button", "layout", "menu", "icon", "common", "cmn")


def walk(fs, directory=0, prefix="", seen=None):
    if seen is None:
        seen = set()
    if directory in seen:
        raise ValueError("Repeated directory entry in RomFS")
    seen.add(directory)
    _, child, entry, _ = fs._dir(directory)
    file_seen = set()
    while entry != END:
        if entry in file_seen:
            raise ValueError("Repeated file entry in RomFS")
        file_seen.add(entry)
        entry, _, size, name = fs._file(entry)
        yield prefix + name, size
    while child != END:
        sibling, _, _, name = fs._dir(child)
        yield from walk(fs, child, prefix + name + "/", seen)
        child = sibling


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("images", nargs="+", type=Path)
    parser.add_argument("-o", "--output", type=Path, default=Path("ui-files-report.txt"))
    args = parser.parse_args()
    lines = []
    for image in args.images:
        lines.append(f"IMAGE: {image.name}")
        with image.open("rb") as f:
            fs = RomFs(f, romfs_offset(f))
            entries = list(walk(fs))
        matches = [(p, s) for p, s in entries if any(k in p.lower() for k in KEYWORDS)]
        lines.append(f"Total files: {len(entries)}; matching UI paths: {len(matches)}")
        for path, size in sorted(matches):
            lines.append(f"{size:10}  {path}")
        lines.append("")
    with args.output.open("x", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print(f"Report written to {args.output.resolve()}; no game files modified.")


if __name__ == "__main__":
    main()
