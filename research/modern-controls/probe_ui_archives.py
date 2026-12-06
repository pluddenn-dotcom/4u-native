#!/usr/bin/env python3
"""Read-only inventory of embedded UI assets in MH4U ARC archives."""
import argparse
from pathlib import Path
import struct
import sys
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "mh4n" / "tools"))
from romfs_image import RomFs, romfs_offset
from probe_ui_files import walk

KEYWORDS = ("icon", "font", "button", "guide", "lyt\\lobby", "lyt\\quest", "lyt\\common")
def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("images", nargs="+", type=Path)
    parser.add_argument("-o", "--output", type=Path, default=Path("ui-archives-report.txt"))
    args = parser.parse_args()
    if args.output.exists():
        parser.error("Output already exists; choose a different -o filename.")
    lines = []
    for image in args.images:
        lines.append(f"IMAGE: {image.name}")
        scanned = 0
        with image.open("rb") as f:
            fs = RomFs(f, romfs_offset(f))
            for path, size in walk(fs):
                if not path.lower().endswith(".arc"):
                    continue
                # Skip other language variants; keep the English and shared data.
                if path.split("/")[0].lower() in {"fre", "ger", "ita", "spa", "jpn"}:
                    continue
                data = fs.read(path)
                if data is None or len(data) < 12 or data[:4] != b"ARC\x00":
                    continue
                version, count = struct.unpack_from("<HH", data, 4)
                if version != 0x13 or 12 + count*80 > len(data):
                    continue
                scanned += 1
                hits = []
                for i in range(count):
                    start = 12+i*80
                    name = data[start:start+64].split(b"\x00",1)[0].decode("ascii", "replace")
                    kind, packed, raw, offset = struct.unpack_from("<4I", data, start+64)
                    if any(k in name.lower() for k in KEYWORDS) and offset+packed <= len(data):
                        hits.append(f"  {kind:08X} {raw & 0x1fffffff:9} {name}")
                if hits:
                    lines.append(path)
                    lines.extend(hits)
        lines.append(f"Archives scanned: {scanned}")
        lines.append("")
    with args.output.open("x", encoding="utf-8") as f:
        f.write("\n".join(lines)+"\n")
    print(f"Report: {args.output.resolve()}; no game files modified.")

if __name__ == "__main__":
    main()
