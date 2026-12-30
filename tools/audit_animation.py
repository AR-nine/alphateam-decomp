"""List candidate timed FIN labels. Keep the generated inventory outside Git."""
import csv
from pathlib import Path
import re
import struct
import sys

from pack import members


def clips(data):
    for m in re.finditer(rb'[a-z][a-z_0-9]{1,63}', data):
        if m.start() < 4 or m.end() + 9 > len(data):
            continue
        if struct.unpack_from('<I', data, m.start()-4)[0] != len(m[0]):
            continue
        start, end, sound = struct.unpack_from('<ffB', data, m.end())
        if 0 <= start < end <= 600 and end-start >= .01 and sound in (0, 1):
            yield m[0].decode(), round(60*(end-start))


def main(root):
    audio = {name.upper() for name, _, _ in members(root/'Audio.pac')}
    actors = {f'T00{i}.FIN' for i in range(11, 17)}
    required = {'at_rest', 'running', 'falling', 'falling_flailing', 'zap',
                'hop_a', 'landing_good', 'lever_pulla', 'victory', 'fidget_a',
                'landing_bad', 'water', 'magma', 'foliage', 'goo', 'turbo',
                'ladder_up', 'ladder_down', 'u0027_launch', 'u0027_at_rest'}
    out = csv.writer(sys.stdout, lineterminator='\n')
    out.writerow(['model', 'label', 'ticks'])
    files = labels = 0
    for name, _, data in members(root/'Fin.pac'):
        if not name.upper().endswith('.FIN'):
            continue
        files += 1
        timed = dict(clips(data))
        for key, ticks in timed.items():
            out.writerow([name, key, ticks])
        labels += len(timed)
        if name.upper() in actors:
            actors.remove(name.upper())
            if required - timed.keys() or name.upper()[:-4]+'_WHOA.DDS' not in audio:
                raise ValueError((name, required - timed.keys()))
            if timed['falling_flailing'] != 32:
                raise ValueError(name)
    if actors:
        raise ValueError(actors)
    print(f'{files} FIN, {labels} candidate labels, 6 agent banks', file=sys.stderr)


if __name__ == '__main__':
    main(Path(sys.argv[1]))
