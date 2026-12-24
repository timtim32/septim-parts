"""python3 -I ground/tools/compare_cases.py PROGRAM FOLDER: draws the recorded ground and far ground of the describing side on the graphics
card, and lets its compare.py judge them. PROGRAM is ground_case, FOLDER the one of the page, with compare.py, light.json, cases and
pictures. The recordings come from the game and are not in this repository.

Here a layer covers the lamps and the glow of what lies below it. In the recordings it does not. So points and draws with lamps or with glow
are judged twice: as they were recorded ("recorded", which does not count), and with that one difference worked out and put in."""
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

GROUPS = ('ground', 'layers', 'lamps', 'glow', 'to-far', 'fog', 'far-ground')
LEAST = 1 / 510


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


def clamp(x):
    return min(max(x, 0), 1)


def faces(bump):
    return unit([2 * x - 1 for x in bump[:3]])


def value(case, row, name):
    first, kind = case['values'][name]
    return row[first // 4:first // 4 + int(kind.split()[0])]


def far_light(n, colour, bump, noise):
    part = max(dot(faces(bump), n['sun way']), 0)
    return [c * (.5 + .5 * noise) * max(a + b * part, 0) for c, a, b in zip(colour, n['sky light'], n['sun light'])]


def lamp_light(lamps, place, ways, way):
    """What the lamps give to a spot that faces `way`; `ways` are right, up and facing."""
    light = [0] * 3
    for lamp in lamps:
        to = [a - b for a, b in zip(lamp['place'], place)]
        part = max(1 - math.sqrt(dot(to, to)) / lamp['reach'], 0) * max(dot(way, unit([dot(w, to) for w in ways])), 0)
        light = [a + part * b for a, b in zip(light, lamp['light'])]
    return light


def in_fog(n, colour, share):
    return [a * (1 - share) + b * share for a, b in zip(colour, n['fog']['colour'])] if n['fog'] else colour


def shader(case, compare, game=False):
    """The pixel half once more, for compare.draw: what comes in is what the vertex half gave, and for ground right, up and the weights.
    With `game` nothing covers the lamps and the glow of the upper layers, as in the recordings."""
    n, pictures = case['numbers'], compare.pictures(case)

    def far(at, right, below, scale=1, move=(0, 0)):
        def look(name, times=1):
            return compare.read(pictures[name], *([(m + x * scale) * times for m, x in zip(move, p)] for p in (at, right, below)))
        coarse = 'far ' if n.get('far blend') else ''
        return far_light(n, look(coarse + 'colour'), look(coarse + 'bump'), look('noise', 20)[0])

    def hills(at, right, below):
        return tuple(in_fog(n, far(at[:2], right[:2], below[:2]), clamp(at[2])))

    def ground(at, right, below):
        places = [p[:2] for p in (at, right, below)]
        out, more, weights, spot = [0] * 3, [0] * 3, [1, *at[21:]], at[6:9]
        ways = [at[15:18], at[18:21], at[9:12]]
        for i in range(n['layers']):
            if weights[i] < LEAST:
                continue
            look = {k: compare.read(pictures['layer %d %s' % (i + 1, k)], *places)
                    for k in ('colour', 'bump', 'glow') if 'layer %d %s' % (i + 1, k) in pictures}
            way = faces(look['bump'])
            part = max(dot(way, at[12:15]), 0)
            light = [a + b * part for a, b in zip(n['sky light'], n['sun light'])]
            lamps, glow = lamp_light(n['lamps'], spot, ways, way), look.get('glow', [0] * 3)
            tint = [weights[i] * a * b for a, b in zip(look['colour'], at[3:6])]
            if game and i:
                more = [a + b * (c + d) for a, b, c, d in zip(more, tint, lamps, glow)]
                lamps = glow = [0] * 3
            out = [a * (1 - weights[i]) + b * (max(c + d, 0) + e) for a, b, c, d, e in zip(out, tint, light, lamps, glow)]
        out = [a + b for a, b in zip(out, more)]
        blend = n['far blend']
        if blend:
            share = clamp((math.dist(spot[:2], blend['centre']) - blend['begins']) / (blend['full'] - blend['begins']))
            if share > 0:
                over = far(*places, blend['per picture place'], blend['picture place'])
                out = [a * (1 - share) + b * share for a, b in zip(out, over)]
        return tuple(in_fog(n, out, clamp(at[2])))
    return hills if case['kind'] == 'far ground' else ground


def seen(program, folder, path):
    compare = load(folder)
    with open(path, encoding='utf-8') as f:
        case = json.load(f)
    data, each = bytes.fromhex(case['rows']), case['row_bytes'] // 4
    rows = [struct.unpack_from('<%df' % each, data, i) for i in range(0, len(data), 4 * each)]
    with tempfile.TemporaryDirectory() as temporary:
        out = [os.path.join(temporary, n) for n in ('result', 'seen')]
        run(program, 'draw', path, *out)
        colours, corners = floats(out[0], 3), floats(out[1], os.path.getsize(out[1]) // 4 // len(rows))
    width = case['colours']['width']
    places, values = [c[:4] for c in corners], [c[4:] for c in corners]
    if case['kind'] == 'ground':
        values = [[*v, *value(case, r, 'right'), *value(case, r, 'up'),
                   *(value(case, r, 'weights') if 'weights' in case['values'] else ())] for v, r in zip(values, rows)]
    card = {(i % width, i // width): c for i, c in enumerate(colours) if c[0] >= 0}
    slow = compare.draw(case, places, values, shader(case, compare))
    corners = ('corners', *compare.corners(case, places))
    if not case['numbers'].get('lamps') and not any(k.endswith('glow') for k in case['pictures']):
        return [('card', *compare.judge(case, card)), ('worked out', *compare.judge(case, slow)), corners]
    game = compare.draw(case, places, values, shader(case, compare, True))
    as_there = {k: [a + b - c for a, b, c in zip(card[k], game[k], slow[k])] for k in card.keys() & game.keys()}
    return [('card', *compare.judge(case, as_there)), ('recorded', *compare.judge(case, card)),
            ('worked out', *compare.judge(case, game)), corners]


def covering(point):
    """How much changes in a point when each layer covers the lamps and the glow below it."""
    ways = [point[k] for k in ('right', 'up', 'facing')]
    game, here = [0] * 3, [0] * 3
    for i, layer in enumerate(point['layers']):
        weight = layer['weight'] if i else 1
        light = lamp_light(point['lamps'], point['place'], ways, faces(layer['bump']))
        light = [weight * (a + b) * c * d
                 for a, b, c, d in zip(light, layer['glow'] or [0] * 3, layer['colour'], point['corner colour'])]
        here = [a * (1 - weight) + b for a, b in zip(here, light)]
        if i == 0:
            game, lowest = [0] * 3, light
        else:
            game, lowest = [a + b for a, b in zip(game, light)], [a * (1 - weight) for a in lowest]
    return [a - b - c for a, b, c in zip(here, game, lowest)]


def points(program, folder, path):
    compare = load(folder)
    with open(path, encoding='utf-8') as f:
        every = json.load(f)
    judged, first = [], 0
    with tempfile.TemporaryDirectory() as temporary:
        out = os.path.join(temporary, 'light')
        run(program, 'light', path, out)
        results = floats(out, 3)
        covered = {}
        for group in GROUPS:
            covered[group] = [dict(p) for p in every[group]]
            if group not in ('lamps', 'glow'):
                continue
            for point in covered[group]:
                if point['far blend'] or point['fog']:
                    sys.exit('a point with lamps or glow and also far ground or fog: not thought of')
                point['colour out'] = [a + b for a, b in zip(point['colour out'], covering(point))]
        changed = os.path.join(temporary, 'light.json')
        with open(changed, 'w', encoding='utf-8') as f:
            json.dump(covered, f)
        for group in GROUPS:
            mine = results[first:first + len(every[group])]
            first += len(every[group])
            for what, source in (('light', changed),) + ((('recorded', path),) if group in ('lamps', 'glow') else ()):
                rest = iter(mine)
                judged.append((what, *compare.light(group, lambda _, rest=rest: next(rest), source)))
    return judged


def main(program, folder):
    cases = [(points, os.path.join(folder, 'light.json'))]
    for path in sorted(glob.glob(os.path.join(folder, 'cases', '*.json'))):
        if not os.path.basename(path).startswith('grass'):
            cases.append((seen, path))
    bad = 0
    with concurrent.futures.ProcessPoolExecutor(3) as pool:
        for results in pool.map(call, [(f, program, folder, p) for f, p in cases]):
            for what, good, text in results:
                differs = what == 'recorded'  # On purpose, so it does not count.
                bad += not good and not differs
                print('good ' if good else 'other' if differs else 'WRONG', '%-10s' % what, text, flush=True)
    print('%d draws and light.json, %d wrong' % (len(cases) - 1, bad))
    return 1 if bad or len(cases) < 2 else 0


def call(work):
    return work[0](*work[1:])


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    sys.exit(main(*(os.path.abspath(a) for a in sys.argv[1:])))
