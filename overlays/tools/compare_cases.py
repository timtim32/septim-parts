"""python3 -I overlays/tools/compare_cases.py PROGRAM FOLDER: draws the recorded small things of the describing side on the graphics card,
puts the single points of light.json through the shaders, and lets the compare.py there judge them. PROGRAM is overlays_case, FOLDER the one
with compare.py, light.json, cases and pictures. The recordings come from the game and are not in this repository."""
import glob
import importlib.util
import json
import os
import struct
import subprocess
import sys
import tempfile


def load(folder):
    spec = importlib.util.spec_from_file_location('overlays', os.path.join(folder, 'compare.py'))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def run(program, what, path, results):
    """-> what the program wrote, as lists of floats"""
    with tempfile.TemporaryDirectory() as temporary:
        out = [os.path.join(temporary, str(i)) for i in range(results)]
        done = subprocess.run([program, what, path] + out, capture_output=True, text=True)
        if done.returncode:
            sys.exit('%s: %s' % (path, done.stderr.strip()))
        lists = []
        for name in out:
            with open(name, 'rb') as f:
                data = f.read()
            lists.append(struct.unpack('<%df' % (len(data) // 4), data))
        return lists


def small(case, compare):
    """The pixel half once more, for compare.draw: what comes in is what the vertex half gave."""
    picture = compare.pictures(case)['colour']

    def shade(at, right, below):
        return tuple(a * b for a, b in zip(compare.read(picture, at, right, below), at[2:]))
    return shade


def draw(program, compare, path, case):
    piece, seen = run(program, 'draw', path, 2)
    width, each = case['colours']['width'], len(seen) // case['vertices']
    pixels = {(i % width, i // width): piece[3 * i:3 * i + 3] for i in range(len(piece) // 3) if piece[3 * i] >= 0}
    corners = [seen[i:i + each] for i in range(0, len(seen), each)]
    places, values = [c[:4] for c in corners], [c[4:] for c in corners]
    return [('card', *compare.judge(case, pixels)),
            ('worked out', *compare.judge(case, compare.draw(case, places, values, small(case, compare)))),
            ('corners', *compare.corners(case, places))]


def points(program, compare, path):
    values, = run(program, 'points', path, 1)
    each = iter([values[i:i + 4] for i in range(0, len(values), 4)])

    def one(point):
        v = next(each)
        return {'colour out': v[:3], 'alpha out': v[3]}
    return [('points', *compare.light('small thing', one))]


def main(program, folder):
    compare = load(folder)
    results = points(program, compare, os.path.join(folder, 'light.json'))
    draws = 0
    for path in sorted(glob.glob(os.path.join(folder, 'cases', '*.json'))):
        with open(path, encoding='utf-8') as f:
            case = json.load(f)
        if case['kind'] == 'small thing':
            results += draw(program, compare, path, case)
            draws += 1
    bad = 0
    for what, good, text in results:
        bad += not good
        print('good ' if good else 'WRONG', '%-10s' % what, text)
    print('%d draws and light.json, %d wrong' % (draws, bad))
    return 1 if bad or not draws else 0


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    sys.exit(main(*(os.path.abspath(a) for a in sys.argv[1:])))
