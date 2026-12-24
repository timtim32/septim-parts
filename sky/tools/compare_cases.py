"""python3 -I sky/tools/compare_cases.py PROGRAM SKY: draws the recorded draws of the sky, the rain and the snow on the graphics card, puts
the single points of sky.json through the shaders, and lets the compare.py of the describing side judge them. PROGRAM is sky_case, SKY the
folder with compare.py, sky.json, cases and pictures. The recordings come from the game and are not in this repository."""
import concurrent.futures
import glob
import importlib.util
import json
import os
import struct
import subprocess
import sys
import tempfile


def load(folder):
    spec = importlib.util.spec_from_file_location('sky', os.path.join(folder, 'compare.py'))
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


def draw(program, folder, path):
    compare = load(folder)
    with open(path, encoding='utf-8') as f:
        case = json.load(f)
    piece, seen = run(program, 'draw', path, 2)
    width, each = case['colours']['width'], len(seen) // case['vertices']
    pixels = {(i % width, i // width): piece[4 * i:4 * i + 4] for i in range(len(piece) // 4)}
    corners = [seen[i:i + 4] for i in range(0, len(seen), each)]
    return [('card', *compare.judge(case, pixels)), ('corners', *compare.corners(case, corners))]


def points(program, folder, path):
    compare = load(folder)
    values, = run(program, 'points', path, 1)
    each = iter([values[i:i + 7] for i in range(0, len(values), 7)])

    def one(point):
        v = next(each)
        return (*v[:4], v[4:])
    return [('points', *compare.points(group, one)) for group in ('colours', 'pictures', 'stars', 'drops')]


def call(work):
    return work[0](*work[1:])


def main(program, folder):
    cases = sorted(glob.glob(os.path.join(folder, 'cases', '*.json')))
    work = [(points, program, folder, os.path.join(folder, 'sky.json'))] + [(draw, program, folder, p) for p in cases]
    bad = 0
    with concurrent.futures.ProcessPoolExecutor(3) as pool:
        for results in pool.map(call, work):
            for what, good, text in results:
                bad += not good
                print('good ' if good else 'WRONG', '%-8s' % what, text, flush=True)
    print('%d draws and sky.json, %d wrong' % (len(cases), bad))
    return 1 if bad or not cases else 0


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    sys.exit(main(*(os.path.abspath(a) for a in sys.argv[1:])))
