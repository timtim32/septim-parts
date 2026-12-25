"""python3 -I water/tools/compare_waves.py PROGRAM FOLDER [CHANCE ...]: makes waves and rain on the graphics card and lets compare.py of the
describing side judge them. PROGRAM is water_waves, FOLDER the one with compare.py and waves.json, which is not in this repository.
CHANCE: sets of chance numbers, to choose one that fits every wind; without any, the one of this part."""
import importlib.util
import os
import struct
import subprocess
import sys
import tempfile

WINDS = {'day': ('5', '100', '0.15'), 'caves': ('9', '35', '1'), 'lava': ('15', '62', '4')}
TIMES = ('0', '600', '3600')  # Seconds. Later the waves stand otherwise, and must be as good.


def main():
    program, folder, *chances = sys.argv[1:]
    spec = importlib.util.spec_from_file_location('compare', os.path.join(folder, 'compare.py'))
    compare = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(compare)

    def judge(kind, side, *words):
        with tempfile.TemporaryDirectory() as place:
            out = os.path.join(place, 'out')
            subprocess.run([program, *words, out], check=True)
            with open(out, 'rb') as f:
                values = struct.unpack('<%df' % (4 * side * side), f.read())
        rows = [[values[4 * (y * side + x):4 * (y * side + x) + 4] for x in range(side)] for y in range(side)]
        return compare.waves(kind, rows)

    good = True
    for chance in chances or ['3729']:
        for kind, wind in WINDS.items():
            for time in TIMES:
                fine, text = judge(kind, 128, 'waves', *wind, time, '128', chance)
                good &= fine
                print('good ' if fine else 'WRONG', 'set', chance, 'after', time, 's', text if not chances else text.split(';')[0])
    if not chances:
        for kind, drops in (('rain, sea, nobody in the water', '266'), ('rain, sea', '1200')):
            fine, text = judge(kind, 256, 'rain', '0.2', '0.5', '0.97', '0.6', drops)
            good &= fine
            print('good ' if fine else 'WRONG', drops, 'drops a second,', text)
    sys.exit(not good)


if __name__ == '__main__':
    main()
