"""Run the opt-in, accelerated desktop route, or check a previous capture."""
from pathlib import Path
import json
import os
import re
import subprocess
import sys

from check_album import verify
from pack import members


def require(value, label):
    if not value:
        raise RuntimeError(label)


def check(folder, data):
    log = (folder / "route.log").read_text(encoding="utf8", errors="replace")
    levels = sorted(n for n, _, _ in members(data / "Etc.pac") if re.fullmatch(r"M[0-4]\d{3}\.PUZ", n))
    require(len(levels) == 55, "expected four lessons and 51 missions")
    require("Mixer ready" in log and "OpenGL " in log, "desktop startup")
    avi = re.search(r"AVI rendered=(\d+) audio=(\d+) lag=(\d+)", log)
    require(avi and int(avi[1]) > 0 and int(avi[2]) >= 300*5880, "AVI playback")
    require("HQ mesh click 0" in log and "HQ mesh click 1" in log, "HQ raycasts")
    require("settings tab=2 russian=0" in log and "settings tab=2 russian=1" in log, "language switch")
    wins = re.findall(r"^won (\S+) stars=(\d+)$", log, re.M)
    require(wins == [(key, str(max(0, i-3))) for i, key in enumerate(levels)], "progress order")
    save = json.loads((folder/"save.json").read_text(encoding="utf8"))
    require(save["completed"] == levels[4:] and save["stars"] == 51, "final save")
    require(save["language"] == "RU", "saved language")
    archive = {n:len(b) for n, _, b in members(data/"Locale_en.pac")}
    objectives = re.findall(r"^objective (\S+) bytes=(\d+) audio=1$", log, re.M)
    require(objectives == [(n, str(archive[n[:5]+"_EN.DDS"])) for n in levels], "objective tracks")
    clips = re.findall(r"^scene (\S+) ticks=\d+ audio=1$", log, re.M)
    expected = sorted(n for n in archive if re.fullmatch(r"M[1-4]\d{3}(LOAD|OGEL[123]|OUTRO)_EN\.DDS", n))
    require(sorted(clips) == sorted(expected + ["MMOUTRO1_EN.DDS"]), "cinematic tracks")
    verify(folder)
    frames = json.loads((folder/"measurements.json").read_text())
    for name in expected:
        if "OGEL" in name:
            require(frames[name+"-subtitle"]["labels"] > 0, "missing subtitle "+name)
    print(len(wins), "wins,",len(clips),"clips,",log.count("audio=ok"),"effects accepted")
    require("unavailable" not in log, "mixer rejected an audio request")


if __name__ == "__main__":
    root = Path(__file__).resolve().parents[1]
    folder = root/"build"/"audit_1to1"
    if sys.argv[1:] != ["--check"]:
        folder.mkdir(parents=True, exist_ok=False)
        with (folder/"route.log").open("wb") as log:
            subprocess.run([str(root/"build"/"windows"/"alpha.exe")], cwd=folder,
                           env=dict(os.environ, ALPHA_VERIFY="1"), stdout=log,
                           stderr=subprocess.STDOUT, check=True, timeout=600)
    check(folder, root.parent/"extracted_game")
