"""Compare the disc's PUZ vocabulary with native modules and the port.
String matches are leads for review, not evidence of implementation parity.
"""
from collections import Counter, defaultdict
import csv
from pathlib import Path
import re
import sys

from inspect_pe import imports
from pack import members


def audit(data, output):
    base = Path(__file__).resolve().parents[1]
    files = [p for folder in ("src", "include") for p in (base / folder).rglob("*")
             if p.suffix in (".cpp", ".hpp")]
    code = "\n".join(p.read_text(encoding="utf-8-sig").lower() for p in files)
    dlls = {}
    imports_count = 0
    for name, _, image in members(data / "Bhvr.pac"):
        if not image.startswith(b"MZ"):
            raise ValueError(name)
        imports_count += len(list(imports(image)))
        dlls[name] = {s.lower() for s in re.findall(rb"([A-Za-z_0-9]+)\0", image)}
    fields = defaultdict(set)
    counts = Counter()
    levels = set()
    portals = {}
    for name, _, body in members(data / "Etc.pac"):
        if not re.fullmatch(r"M[1-4]\d{3}\.PUZ", name):
            continue
        levels.add(name[:5])
        for row in body.decode("latin1").splitlines():
            if row.strip() == "--":
                break
            parts = row.strip().split(";")
            if len(parts) < 10 or parts[0] == "Camera":
                continue
            for key, value in zip(parts[10::3], parts[11::3]):
                if not key:
                    continue
                key = key.lower()
                fields[key].add(name[:5])
                counts[key] += 1
                if key == "ui_select" and value.lower().startswith("portal="):
                    portals[name[:5]] = value[7:].upper()
    ordered = sorted(levels)
    if len(ordered) != 51:
        raise ValueError("Campaign catalog incomplete")
    print("portals differing from lexical order",
          [(a, portals[a], b) for a, b in zip(ordered, ordered[1:])
           if a in portals and portals[a] != b])
    print(len(files), "sources", len(dlls), "modules", imports_count, "imports")
    with output.open("w", newline="", encoding="utf-8") as f:
        out = csv.writer(f)
        out.writerow(["key", "uses", "levels", "quoted_in_code", "native_strings", "missions"])
        for key, levels in sorted(fields.items()):
            native = sorted(name for name, symbols in dlls.items() if key.encode() in symbols)
            out.writerow([key, counts[key], len(levels), int(f'"{key}"' in code),
                          " ".join(native), " ".join(sorted(levels))])


if __name__ == "__main__":
    audit(Path(sys.argv[1]), Path(sys.argv[2]))
