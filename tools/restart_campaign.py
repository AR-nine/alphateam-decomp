"""Run each campaign mission with a fresh process and a private profile."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile


def run(executable, data):
    with tempfile.TemporaryDirectory() as directory:
        save = Path(directory) / "save.json"
        previous = set()
        for expected in range(1, 53):
            subprocess.run([executable, data, directory, "--advance"], check=True,
                           stdout=subprocess.DEVNULL, timeout=30)
            profile = json.loads(save.read_text(encoding="utf-8"))
            current = set(profile["completed"])
            if not previous <= current or len(current) != min(expected, 51) or profile["stars"] != len(current):
                raise RuntimeError(f"Incorrect progress at launch {expected}")
            previous = current
        print("Verified 0 to 51 stars across 52 launches")


if __name__ == "__main__":
    run(*sys.argv[1:])
