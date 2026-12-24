"""python3 -I things/tools/compare_cases.py PROGRAM PLAIN: draws the recorded things and bodies of the describing side on the
graphics card, and lets its compare.py judge them. PROGRAM is things_case, PLAIN the folder with compare.py, light.json, cases and
pictures. The recordings come from the game and are not in this repository. Those with lamps or with a glow picture are left out:
the shaders do not have that yet."""
import concurrent.futures
import glob
import importlib.util
import json
import math
import os
import struct
import subprocess
import sys
import tempfile

SEEN = 22  # Numbers that the vertex half gives for a corner.
GROUPS = ('plain', 'lamps', 'shine', 'glow', 'fog', 'fading')


def run(program, *words):
    done = subprocess.run([program, *words], capture_output=True, text=True)
    if done.returncode:
        sys.exit('%s: %s' % (words[1], done.stderr.strip()))


def floats(path, each):
    with open(path, 'rb') as f:
        data = f.read()
    values = struct.unpack('<%df' % (len(data) // 4), data)
    return [values[i:i + each] for i in range(0, len(values), each)]


def load(folder):
    spec = importlib.util.spec_from_file_location('compare', os.path.join(folder, 'compare.py'))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def unit(a):
    length = math.sqrt(max(dot(a, a), 1e-12))
    return [x / length for x in a]


def shine(middle, power, angle):
    end, t = min(max(angle + .5, 0), 1), min(max((angle - .1) / .2, 0), 1)
    return max(middle, 1e-4) ** power * (end + (1 - end) * t * t * (3 - 2 * t))


def thing(case, compare):
    """The pixel half once more, for compare.draw: what comes in is what the vertex half gave."""
    n, pictures = case['numbers'], compare.pictures(case)

    def shade(at, right, below):
        look = {k: compare.read(p, at, right, below) for k, p in pictures.items()}
        colour, bump = look.get('colour', (0, 0, 0, 1)), look['bump']
        if case['cut-off'] is not None and colour[3] * 255 <= case['cut-off']:
            return None
        faces = unit([2 * x - 1 for x in bump[:3]])
        light, bright = list(n['sky light']), [0] * 3
        for way, middle, strength in ((at[12:15], at[15:18], n['sun light']),):
            angle = dot(faces, way)
            light = [a + b * max(angle, 0) for a, b in zip(light, strength)]
            if n['has shine']:
                part = shine(dot(faces, unit(middle)), n['shine power'], dot(faces, unit(way))) * bump[3]
                bright = [a + min(b * part, 1) for a, b in zip(bright, strength)]
        far = min(max(at[2], 0), 1)
        alpha = colour[3] * n['solid'] if case['laid'] == 'mixes' else 1
        return tuple(((colour[k] * at[3 + k] * max(light[k], 0) + bright[k]) * (1 - far) + n['fog colour'][k] * far) * alpha
                     for k in range(3))
    return shade


def seen(program, folder, path):
    compare = load(folder)
    with open(path, encoding='utf-8') as f:
        case = json.load(f)
    with tempfile.TemporaryDirectory() as temporary:
        out = [os.path.join(temporary, n) for n in ('result', 'seen')]
        run(program, 'draw', path, *out)
        colours, corners = floats(out[0], 3), floats(out[1], SEEN)
    width = case['colours']['width']
    places, values = [c[:4] for c in corners], [c[4:] for c in corners]
    return [('card', *compare.judge(case, {(i % width, i // width): c for i, c in enumerate(colours) if c[0] >= 0})),
            ('worked out', *compare.judge(case, compare.draw(case, places, values, thing(case, compare)))),
            ('corners', *compare.corners(case, places))]


def points(program, folder, path):
    compare = load(folder)
    with open(path, encoding='utf-8') as f:
        every = {g: [p for p in points if not p['lamps'] and not any(p['own light'])] for g, points in json.load(f).items() if g in GROUPS}
    counts = {g: len(p) for g, p in every.items()}
    with tempfile.TemporaryDirectory() as temporary:
        out, path = (os.path.join(temporary, n) for n in ('light', 'some'))
        with open(path, 'w', encoding='utf-8') as f:
            json.dump(every, f)
        run(program, 'light', path, out)
        results = floats(out, 4)
        return judge(compare, path, counts, results)


def judge(compare, path, counts, results):
    judged, first = [], 0
    for group in [g for g in GROUPS if counts[g]]:
        rest, last = iter(results[first:first + counts[group]]), [None, None]

        def give(point):  # Asked more than once for each point.
            if last[0] is not point:
                last[:] = point, next(rest)
            return last[1]
        judged.append(('light', *compare.light(group, give, path)))
        first += counts[group]
    return judged


def main(program, folder):
    cases = [(points, os.path.join(folder, 'light.json'))]
    for path in sorted(glob.glob(os.path.join(folder, 'cases', '*.json'))):
        with open(path, encoding='utf-8') as f:
            case = json.load(f)
        if not case['numbers']['lamps'] and 'glow' not in case['pictures']:
            cases.append((seen, path))
    bad = 0
    with concurrent.futures.ProcessPoolExecutor(3) as pool:
        for results in pool.map(call, [(f, program, folder, p) for f, p in cases]):
            for what, good, text in results:
                bad += not good
                print('good ' if good else 'WRONG', '%-10s' % what, text, flush=True)
    print('%d draws and light.json, %d wrong' % (len(cases) - 1, bad))
    return 1 if bad or len(cases) < 2 else 0


def call(work):
    return work[0](*work[1:])


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    sys.exit(main(*(os.path.abspath(a) for a in sys.argv[1:])))
