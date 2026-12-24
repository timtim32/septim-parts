"""python3 -I overlays/tools/compare_cases.py PROGRAM FOLDER: draws the recorded overlays of the describing side on the graphics card,
puts the single points of light.json through the shaders, and lets the compare.py there judge them. PROGRAM is overlays_case, FOLDER the one
with compare.py, light.json, cases and pictures. The recordings come from the game and are not in this repository."""
import glob
import importlib.util
import json
import math
import os
import struct
import subprocess
import sys
import tempfile


# In the order in which overlays_case gives them.
GROUPS = ('small thing', 'glow', 'glow, fog', 'blood on a body', 'blood on a wall', 'blood on a wall, more stains',
          'blood on a wall, holes', 'mirror', 'bending, thing', 'bending, air')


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
    # What is seen in the end is not below 0. -1 is where nothing was drawn, so a pixel that is dark in all three is told by that.
    pixels = {(i % width, i // width): [max(x, 0) for x in piece[3 * i:3 * i + 3]]
              for i in range(len(piece) // 3) if tuple(piece[3 * i:3 * i + 3]) != (-1, -1, -1)}
    corners = [seen[i:i + each] for i in range(0, len(seen), each)]
    places, values = [c[:4] for c in corners], [c[4:] for c in corners]
    results = [('card', *compare.judge(case, pixels)), ('corners', *compare.corners(case, places))]
    if case['kind'] == 'small thing':
        results.insert(1, ('worked out', *compare.judge(case, compare.draw(case, places, values, small(case, compare)))))
    return results


def way_of(side, across, down):
    """The way that looks at this place in the same side of a cube as the way `side` does, as compare.side has it"""
    s, t = 2 * across - 1, 2 * down - 1
    x, y, z = side
    a, b, c = abs(x), abs(y), abs(z)
    if a >= b and a >= c:
        way = (1, -t, -s) if x > 0 else (-1, -t, s)
    elif b >= c:
        way = (s, 1, t) if y > 0 else (s, -1, -t)
    else:
        way = (s, -t, 1) if z > 0 else (-s, -t, -1)
    return [q / math.sqrt(sum(k * k for k in way)) for q in way]


def points(program, compare, path):
    with open(path, encoding='utf-8') as f:
        light = json.load(f)
    values, = run(program, 'points', path, 1)
    places, = run(program, 'places', path, 1)
    values, places = (iter([v[i:i + 4] for i in range(0, len(v), 4)]) for v in (values, places))
    results = []
    for group in GROUPS:
        # In the order of the group: `compare.light` asks for each point once.
        def one(point):
            v, at = next(values), next(places)
            if 'stains' in point:  # The colour is taken times how strong it is, and where nothing is left nothing is drawn.
                each = [at] + [next(places) for _ in point['stains'][1:]]
                seen = [0] * 4 if v[:3] == (-1, -1, -1) else v
                return {'colour out': seen[:3], 'alpha out': seen[3],
                        'stain places': [(q[0] / q[3], q[1] / q[3]) for q in each]}
            if 'shift' in point:
                got = {'shift': v[:2]}
                if 'bump place' in point:  # Each of the two directions tells one part of the place.
                    got['shift'] = [q * v[3] for q in v[:2]]
                    got['bump place'] = [-q[1] / q[0] for q in (at, next(places))]
                return got
            return {'colour out': v[:3], 'alpha out': v[3], 'pattern place': at[:2], 'stain place': at[:2],
                    'mirror way': way_of(point.get('mirror way', (0, 0, 1)), at[0], at[1])}
        if group == 'mirror':  # A mirror is added whole: its alpha says nothing.
            light_of = one
            one = lambda point: {**light_of(point), 'alpha out': point['alpha out']}
        results.append(('points', *compare.light(group, one)))
    assert sum(len(light[g]) for g in GROUPS) == sum(len(g) for g in light.values())
    return results


def main(program, folder):
    compare = load(folder)
    results = points(program, compare, os.path.join(folder, 'light.json'))
    draws = 0
    for path in sorted(glob.glob(os.path.join(folder, 'cases', '*.json'))):
        with open(path, encoding='utf-8') as f:
            case = json.load(f)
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
