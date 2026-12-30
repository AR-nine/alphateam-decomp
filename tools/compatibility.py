"""Check local audio headers and aggregate per-episode simulation outcomes."""
import argparse
from collections import Counter
from pathlib import Path
import re
import struct
import subprocess
from pack import members


def inventory(root):
    count = Counter()
    for name in ('Audio', 'Ambient', 'Locale_en'):
        for file, _, data in members(root / (name + '.pac')):
            if not file.upper().endswith('.DDS'):
                continue
            fmt, channels, rate, speed, align, bits, extra = struct.unpack_from('<HHIIHHH', data)
            if (fmt != 1 or bits != 16 or align != channels * 2 or speed != align * rate
                    or extra or len(data) <= 18 or (len(data) - 18) % align):
                raise ValueError(file)
            count[name, channels, rate] += 1
    print('PCM', sum(count.values()), dict(count))
    for file, _, data in members(root / 'Fin.pac'):
        if re.fullmatch(r'T001[1-6]\.FIN', file.upper()):
            for clip in (b'running', b'victory'):
                at = data.index(clip) + len(clip) + 8
                size = struct.unpack_from('<I', data, at + 1)[0] if data[at] else 0
                print(file, clip.decode(), data[at + 5:at + 5 + size].decode('ascii') or '-')


def audit(binary, root):
    result = subprocess.run([binary.resolve(), '--audit', root.resolve()],
                            stdout=subprocess.PIPE, check=True)
    text = result.stdout.decode('ascii', errors='replace')
    matches = re.findall(r'^(baseline|trial) (M([1-4])\d{3}\.PUZ) .*?state=(\d)', text, re.M)
    totals = Counter()
    for mode, level, episode, status in matches:
        totals[mode, episode, int(status)] += 1
    for episode in '1234':
        print('Episode', episode, 'running / blocked / complete')
        for mode in ('baseline', 'trial'):
            print(mode, [totals[mode, episode, status] for status in (1, 2, 3)])
    print('Complete', [level for mode, level, _, status in matches
                       if mode == 'trial' and status == '3'])
    if len({level for _, level, _, _ in matches}) < 25:
        raise ValueError('Expected at least 25 distinct missions')
    print(text.splitlines()[-1])


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('binary', type=Path)
    parser.add_argument('data', type=Path)
    args = parser.parse_args()
    inventory(args.data)
    audit(args.binary, args.data)
