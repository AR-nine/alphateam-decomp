"""Check every campaign trial against the iteration 7 baseline and require a full clear."""
from pathlib import Path
import re
import subprocess
import sys

BASELINE = set("1010 1020 1030 1040 1050 1060 1065 1070 1080 1085 1100 "
               "2030 2040 2050 2100 2110 2160 3040 3050 4060".split())
GAINS = set("1090 1095 1110 1120 1140 2010 2020 2060 2090 2130 3010 3030 3070 3080 3090 4010 4020 4040 4050".split())


def check(log):
    trials = re.findall(r"^trial M([1-4]\d{3})\.PUZ complete=([01]) ", log, re.M)
    won = {key for key, ok in trials if ok == "1"}
    ids = {key for key, ok in trials}
    if len(ids) != 51 or len(trials) != 51 or "audited=111 incomplete=0" not in log:
        raise ValueError("incomplete catalog")
    # The stock M1020 arrows lead into a gap. A successful saved plan
    # alone cannot catch walking through the missing strip of floor.
    if not re.search(r"^baseline M1020\.PUZ state=2\s*$", log, re.M):
        raise ValueError("M1020 must stop at the gap before applying the solution")
    stock = re.findall(r"^baseline M([1-4]\d{3})\.PUZ state=(\d+)\s*$", log, re.M)
    if len(stock) != 51 or {key for key, _ in stock} != ids:
        raise ValueError("missing negative trials")
    automatic = {key for key, state in stock if state == "3"}
    print("stock completions requiring review", len(automatic), sorted(automatic))
    # Track pre-existing auto-completions separately from verified solutions.
    unexpected = automatic - set("1050 1060 1070 2110 2160 3050".split())
    if unexpected:
        raise ValueError(f"new unassisted completions {sorted(unexpected)}")
    previous = BASELINE | GAINS
    print("episode total previous current remaining")
    for ep in "1234":
        names = {key for key in ids if key.startswith(ep)}
        print(ep, len(names), len(names & previous), len(names & won), sorted(names - won))
    print("total", len(ids), len(previous), len(won))
    lost = (previous | ids) - won
    if lost:
        raise ValueError(f"regressions {sorted(lost)}")


if __name__ == "__main__":
    run = subprocess.run([str(Path(sys.argv[1]).resolve()), "--audit", sys.argv[2]],
                         capture_output=True, check=True, timeout=90)
    check(run.stdout.decode("utf-8", errors="replace"))
