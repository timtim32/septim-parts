"""python3 -I shadows/tools/compare_cases.py PROGRAM FOLDER: draws the recorded draws of the describing side on the graphics
card, and lets its compare.py judge them. PROGRAM is shadows_case, FOLDER holds compare.py, cases and pictures. Leaves are
left out: there is no shader for them yet. The recordings come from the game and are not in this repository."""
import glob
import importlib.util
import json
import os
import struct
import subprocess
import sys
import tempfile


def floats(path):
    with open(path, 'rb') as f:
        data = f.read()
    return struct.unpack('<%df' % (len(data) // 4), data)


def places(case):
    at = case['values'].get('picture place')
    rows = bytes.fromhex(case['rows'])
    return at and [struct.unpack_from('<2f', rows, i * case['row_bytes'] + at[0]) for i in range(case['vertices'])]


def main(program, folder):
    spec = importlib.util.spec_from_file_location('compare', os.path.join(folder, 'compare.py'))
    compare = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(compare)
    bad = count = 0
    with tempfile.TemporaryDirectory() as temporary:
        out = [os.path.join(temporary, n) for n in ('depth', 'corners')]
        for path in sorted(glob.glob(os.path.join(folder, 'cases', '*.json'))):
            with open(path, encoding='utf-8') as f:
                case = json.load(f)
            if case['shape'] == 'leaves':
                continue
            count += 1
            run = subprocess.run([program, path] + out, capture_output=True, text=True)
            if run.returncode:
                sys.exit('%s: %s' % (case['name'], run.stderr.strip()))
            four = floats(out[1])
            corners = [four[i:i + 4] for i in range(0, len(four), 4)]
            results = [compare.judge(case, floats(out[0])), compare.corners(case, corners),
                       compare.judge(case, compare.draw(case, corners, places(case), folder))]
            beside = int(run.stdout.rsplit(':', 1)[1].split()[0])
            results.append((beside == 0, '%d pixels beside the piece' % beside))
            for what, (good, text) in zip(('card', 'corners', 'worked out', 'beside'), results):
                bad += not good
                print('good ' if good else 'WRONG', '%-10s' % what, text)
    print('%d draws, %d wrong' % (count, bad))
    return 1 if bad or not count else 0


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    sys.exit(main(os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])))
