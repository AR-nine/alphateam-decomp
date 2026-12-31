"""Check screenshots against depth samples and FNT2 ink rectangles."""
import itertools
import json
from pathlib import Path
import re
import sys

from PIL import Image, ImageStat


def verify(root):
    log = (root / "route.log").read_text(encoding="utf8", errors="replace")
    depth = {name: float(z) for name, z in re.findall(r"^capture (\S+) depth=([\d.]+)", log, re.M)}
    boxes = {}
    for line in log.splitlines():
        if line.startswith("ink "):
            _, key, *coords = line.split()
            x, y, w, h = map(float, coords)
            boxes.setdefault(key, []).append((x, y, x+w, y+h))
    expected = {"hq", "intro", "missions", "credits", "final"}
    for key in ("M1010", "M2010", "M3010", "M4010", "M4070"):
        expected.update(f"{key}.PUZ-{state}" for state in ("brief", "context", "victory"))
    report = {}
    failures = []
    for file in sorted(root.glob("*.bmp")):
        key = file.stem
        with Image.open(file) as im:
            gray = im.convert("L")
            contrast = ImageStat.Stat(gray).stddev[0]
            coverage = sum(gray.histogram()[16:]) / (im.width*im.height)
        ink = boxes.get(key, [])
        overlaps = 0
        for a, b in itertools.combinations(ink, 2):
            dx, dy = (min(a[k+2], b[k+2])-max(a[k], b[k]) for k in (0, 1))
            overlaps += dx > 2 and dy > 2
        outside = sum(x < -1 or y < -1 or r > 1153 or bottom > 721 for x,y,r,bottom in ink)
        report[key] = dict(contrast=round(contrast,2), visible=round(coverage,3),
                           depth=depth.get(key), labels=len(ink), overlaps=overlaps, outside=outside)
        if contrast < 5 or coverage < .02 or overlaps or outside or (key != "intro" and not depth.get(key)):
            failures.append(key)
    missing = sorted(expected - report.keys())
    (root/"measurements.json").write_text(json.dumps(report, indent=2),encoding="utf8")
    print(len(report), "frames, missing", missing, "review", failures)
    for key in failures:
        print(key, report[key])
    if missing or failures:
        raise SystemExit(1)


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
