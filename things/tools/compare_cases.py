"""python3 -I things/tools/compare_cases.py PROGRAM FOLDER: draws the recorded things and bodies of the describing side on the
graphics card, and lets its compare.py judge them. PROGRAM is things_case, FOLDER the one of a page, with compare.py, light.json, cases
and pictures: that of plain things, of stone with depth, or of people. The recordings come from the game and are not in this repository."""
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

GROUPS = ('plain', 'lamps', 'stone', 'lamp', 'shine', 'glow', 'fog', 'fading', 'all lamps', 'all lamps, shine',
          'skin', 'skin, lamp', 'skin, fog', 'eyes', 'hair', 'hair, lamps', 'hair, fog')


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


def here(at, way):
    return unit([dot(unit(at[k:k + 3]), way) for k in (12, 15, 9)])


def thing(case, compare):
    """The pixel half once more, for compare.draw: what comes in is what the vertex half gave."""
    n, pictures, stone = case['numbers'], compare.pictures(case), case.get('kind', '').startswith('stone')
    skin = case.get('kind', '').startswith('skin')
    fine = case.get('kind', '').startswith('all lamps')  # What comes in is then how the surface lies, in place of the ways.

    def shade(at, right, below):
        if stone:  # What comes in last is the way to the eye.
            height, eye = compare.read(pictures['colour'], at, right, below)[3], unit(at[-3:])
            at = [at[0] + (height - .5) * .04 * eye[0], at[1] + (height - .5) * .04 * eye[1], *at[2:]]
        look = {k: compare.read(p, at, right, below) for k, p in pictures.items()}
        colour, bump = look.get('colour', (0, 0, 0, 1)), look['bump']
        if stone:
            colour = (*colour[:3], 1)
        if case['cut-off'] is not None and not stone and colour[3] * 255 <= case['cut-off']:
            return None
        faces = unit([2 * x - 1 for x in bump[:3]])
        light, bright, edge = list(n['sky light']), [0] * 3, 0
        if skin:  # What comes in last is the way to the eye.
            edge = .5 * (1 - max(dot(faces, unit(at[-3:])), 0)) ** 3
            tone, detail = look.get('face tone', [.5] * 3), look.get('face detail', [.25] * 3)
            colour = [max(a + 2 * b - 1, 0) * 4 * c for a, b, c in zip(look.get('colour', [1] * 3), tone, detail)] + [1]
        lights, toward = [n['sun light']], [n['sun way']]
        for lamp in n['lamps']:
            away = [a - b for a, b in zip(lamp['place'], at[6:9])]
            toward.append(away)
            part = max(1 - dot(away, away) / lamp['reach'] ** 2, 0)
            lights.append([part * x for x in lamp['light']])
        for i, strength in enumerate(lights):
            if fine:
                way = here(at, toward[i])
                eye = unit([a - b for a, b in zip(n['eye'], at[6:9])])
                middle = here(at, [a + b for a, b in zip(unit(toward[i]), eye)])
            else:
                way, middle = at[12 + 6 * i:15 + 6 * i], at[15 + 6 * i:18 + 6 * i]
                if skin and i:  # One way for each lamp, behind the two of the sun.
                    way, middle = at[15 + 3 * i:18 + 3 * i], (0, 0, 0)
                if i:  # For a lamp what the corners give is a direction only.
                    way = unit(way)
            angle = dot(faces, way)
            light = [a + b * (max(angle, 0) + edge) for a, b in zip(light, strength)]
            if n.get('has shine'):
                part = shine(dot(faces, unit(middle)), n['shine power'], dot(faces, unit(way))) * bump[3]
                bright = [a + min(b * part, 1) for a, b in zip(bright, strength)]
        own = [a * b for a, b in zip(look.get('glow', (0, 0, 0)), n.get('own light', (0, 0, 0)))]
        light = [max(a, 0) + b for a, b in zip(light, own)]
        far = min(max(at[2], 0), 1)
        alpha = colour[3] * n['solid'] if case['laid'] == 'mixes' else 1
        if hasattr(compare, 'band'):  # Of people: there the mixing is done in draw, and it wants the alpha too.
            alpha = 1
        return tuple(((colour[k] * at[3 + k] * light[k] + bright[k]) * (1 - far) + n['fog colour'][k] * far) * alpha
                     for k in range(3)) + ((colour[3] * n['solid'],) if hasattr(compare, 'band') else ())
    return shade


def hair(case, compare):
    """The same for hair."""
    n, pictures = case['numbers'], compare.pictures(case)

    def shade(at, right, below):
        look = {k: compare.read(p, at, right, below) for k, p in pictures.items()}
        colour, bump, layer, grown = look['colour'], look['bump'], look['layer'], at[4]
        dye = [2 * (.5 + (x - .5) * grown) for x in n['hair colour']]
        faces = unit([2 * x - 1 for x in bump[:3]])
        soft = unit([faces[0], faces[1], faces[2] + 2])
        leans = unit([soft[0] - .05, *soft[1:]])
        eye = unit([a - b for a, b in zip(n['eye'], at[6:9])])
        light, bright = list(n['sky light']), [0] * 3
        for lamp in [None, *n['lamps']]:
            way, strength = n['sun way'], n['sun light']
            if lamp:
                way = [a - b for a, b in zip(lamp['place'], at[6:9])]
                part = max(1 - dot(way, way) / lamp['reach'] ** 2, 0)
                way, strength = unit(way), [part * x for x in lamp['light']]
            to, middle = here(at, way), here(at, [a + b for a, b in zip(way, eye)])
            first, second = ([max(dot(x, y), 0) for y in (to, middle)] for x in (soft, leans))
            if lamp:
                bands = [.7 * (1 - abs(first[0] - first[1])) ** 30] * 3
            else:
                bands = [.7 * compare.band(*first) + x * compare.band(*second) for x in dye]
            light = [a + max(dot(faces, to), 0) * b for a, b in zip(light, strength)]
            bright = [a + b * c * max(to[2], 0) * bump[3] * grown for a, b, c in zip(bright, strength, bands)]
        far = min(max(at[2], 0), 1) if n['has fog'] else 0
        base = [(a + (b - a) * layer[3]) * c for a, b, c in zip(colour, layer, dye)]
        return (*((a * max(b, 0) + c) * (1 - far) + d * far for a, b, c, d in zip(base, light, bright, n['fog colour'])),
                colour[3] * n['solid'])
    return shade


def eye(case, compare):
    """The same for the mirror over an eye."""
    n, pictures = case['numbers'], compare.pictures(case)

    def shade(at, right, below):
        toward, faces = unit(at[9:12]), at[6:9]
        way = [2 * dot(faces, toward) * a - b for a, b in zip(faces, toward)]
        part = 3 * at[2] * n['strength'] * compare.read(pictures['colour'], at, right, below)[3]
        return (*(part * a * b * c for a, b, c in zip(compare.side(pictures['mirror'], way), n['light'], at[3:6])), 1)
    return shade


def seen(program, folder, path):
    compare = load(folder)
    with open(path, encoding='utf-8') as f:
        case = json.load(f)
    with tempfile.TemporaryDirectory() as temporary:
        out = [os.path.join(temporary, n) for n in ('result', 'seen')]
        run(program, 'draw', path, *out)
        colours, corners = floats(out[0], 3), floats(out[1], os.path.getsize(out[1]) // 4 // len(case['corners']))
    width = case['colours']['width']
    places, values = [c[:4] for c in corners], [c[4:] for c in corners]
    shade = eye if 'middle in world' in case['numbers'] else hair if 'hair colour' in case['numbers'] else thing
    return [('card', *compare.judge(case, {(i % width, i // width): c for i, c in enumerate(colours) if c[0] >= 0})),
            ('worked out', *compare.judge(case, compare.draw(case, places, values, shade(case, compare)))),
            ('corners', *compare.corners(case, places))]


def points(program, folder, path):
    compare = load(folder)
    with open(path, encoding='utf-8') as f:
        every = json.load(f)
    counts = {g: len(every[g]) for g in GROUPS if g in every}
    with tempfile.TemporaryDirectory() as temporary:
        out = os.path.join(temporary, 'light')
        run(program, 'light', path, out)
        results = floats(out, 4)
        moves = []
        if hasattr(compare, 'move'):
            run(program, 'moves', path, out)
            moves = floats(out, 2)
    judged, first = [], 0
    for group in counts:
        rest, last = iter(results[first:first + counts[group]]), [None, None]

        def give(point):  # Asked more than once for each point.
            if last[0] is not point:
                last[:] = point, next(rest)
            return last[1]
        judged.append(('light', *compare.light(group, give)))
        if moves and 'move' in every[group][0]:
            rest, last = iter(moves[first:first + counts[group]]), [None, None]
            judged.append(('move', *compare.move(group, give)))
        first += counts[group]
    return judged


def main(program, folder):
    cases = [(points, os.path.join(folder, 'light.json'))]
    for path in sorted(glob.glob(os.path.join(folder, 'cases', '*.json'))):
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
