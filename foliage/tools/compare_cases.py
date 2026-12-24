"""python3 -I foliage/tools/compare_cases.py PROGRAM SHADOWS TREES: draws the recorded leaves of the describing side on the graphics
card, and lets its compare.py judge them. PROGRAM is foliage_case, SHADOWS and TREES the folders of the
shadows and of the picture, each with compare.py, cases and pictures. The recordings come from the game and are not in this repository."""
import concurrent.futures
import glob
import importlib.util
import json
import os
import struct
import subprocess
import sys
import tempfile


def floats(path, each):
    with open(path, 'rb') as f:
        data = f.read()
    values = struct.unpack('<%df' % (len(data) // 4), data)
    return [values[i:i + each] for i in range(0, len(values), each)] if each > 1 else values


def load(name, folder):
    spec = importlib.util.spec_from_file_location(name, os.path.join(folder, 'compare.py'))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def draw(program, path, each, *phases):
    """-> the piece, `each` numbers a pixel, what the vertex half gives for each corner, and the pixels beside the piece"""
    with tempfile.TemporaryDirectory() as temporary:
        out = [os.path.join(temporary, n) for n in ('result', 'seen')]
        run = subprocess.run([program, 'draw', path] + out + [repr(p) for p in phases], capture_output=True, text=True)
        if run.returncode:
            sys.exit('%s: %s' % (path, run.stderr.strip()))
        with open(path, encoding='utf-8') as f:
            corners = json.load(f)['vertices']
        return floats(out[0], each), floats(out[1], os.path.getsize(out[1]) // 4 // corners), int(
            run.stdout.rsplit(':', 1)[1].split()[0])


def shadow(program, folder, path):
    compare = load('shadows', folder)
    with open(path, encoding='utf-8') as f:
        case = json.load(f)
    depth, seen, beside = draw(program, path, 1)
    corners, places = [s[:4] for s in seen], [s[4:6] for s in seen]
    results = [('card', *compare.judge(case, depth)),
               ('worked out', *compare.judge(case, compare.draw(case, corners, places, folder)))]
    if 'still' in case:
        # As moments() of compare.py: sixteen of them, with the same wind.
        n = case['numbers']
        moments = [[s[:4] for s in draw(program, path, 1, m['rock phase'] - n['rock phase'],
                                        m['rustle phase'] - n['rustle phase'])[1]] for m in compare.moments(case)]
        results.append(('swing', *compare.leaves(case, moments)[:2]))
    else:
        results += [('corners', *compare.corners(case, corners)), ('beside', beside == 0, '%d pixels beside the piece' % beside)]
    return results


def leaf(case, compare):
    """The pixel half of leaves once more, for compare.draw: what comes in is what the vertex half gave."""
    n, picture = case['numbers'], compare.pictures(case)['colour']
    sky, sun, lamp, fog = (n[k] for k in ('sky light', 'sun light', 'lamp light', 'fog colour'))

    def shade(at, right, below):
        colour = compare.read(picture, at, right, below)
        if colour[3] * 255 <= n['cut-off']:
            return None
        shade, direct, near, far, wrap, through = at[2:8]
        far = min(max(far, 0), 1)
        light = [sky[k] * shade + sun[k] * (direct + wrap + through * (1.15, 1, .45)[k]) + lamp[k] * near for k in range(3)]
        return tuple(colour[k] * light[k] * (1 - far) + fog[k] * far for k in range(3))
    return shade


def seen(program, folder, path):
    compare = load('trees', folder)
    with open(path, encoding='utf-8') as f:
        case = json.load(f)
    colours, corners, _ = draw(program, path, 3)  # Recorded is only a piece of the picture.
    width = case['colours']['width']
    places, values = [c[:4] for c in corners], [c[4:] for c in corners]
    results = [('card', *compare.judge(case, {(i % width, i // width): c for i, c in enumerate(colours) if c[0] >= 0})),
               ('worked out', *compare.judge(case, compare.draw(case, places, values, leaf(case, compare))))]
    if 'corners' in case:
        results.append(('corners', *compare.corners(case, places)))
    return results


def points(program, folder, path):
    compare = load('trees', folder)
    with tempfile.TemporaryDirectory() as temporary:
        out = os.path.join(temporary, 'light')
        run = subprocess.run([program, 'light', path, out], capture_output=True, text=True)
        if run.returncode:
            sys.exit('%s: %s' % (path, run.stderr.strip()))
        light = iter(floats(out, 3))
    return [('light', *compare.light('leaves', lambda point: next(light)))]


def main(program, shadows, trees):
    cases = [(shadow, shadows, p) for p in sorted(glob.glob(os.path.join(shadows, 'cases', 'leaves-*.json')))]
    cases += [(seen, trees, p) for p in sorted(glob.glob(os.path.join(trees, 'cases', 'leaves-*.json')))]
    cases.append((points, trees, os.path.join(trees, 'light.json')))
    bad = 0
    with concurrent.futures.ProcessPoolExecutor(3) as pool:
        for results in pool.map(call, [(f, program, folder, p) for f, folder, p in cases]):
            for what, good, text in results:
                bad += not good
                print('good ' if good else 'WRONG', '%-10s' % what, text, flush=True)
    print('%d draws and light.json, %d wrong' % (len(cases) - 1, bad))
    return 1 if bad or len(cases) < 2 else 0


def call(work):
    return work[0](*work[1:])


if __name__ == '__main__':
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    sys.exit(main(*(os.path.abspath(a) for a in sys.argv[1:])))
