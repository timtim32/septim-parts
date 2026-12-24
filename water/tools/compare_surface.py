"""python3 -I water/tools/compare_surface.py PROGRAM FOLDER: draws the recorded water and lava of the describing side on the graphics card
and works them out once more by hand, and lets its compare.py judge both. PROGRAM is surface_case, FOLDER the one of the page, with
compare.py, water.json, cases and pictures. The recordings come from the game and are not in this repository."""
import math
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../common/tools'))
import comparing
from comparing import cut, dot, dots, held, read, run

GROUPS = ('near', 'shore', 'wading', 'far', 'near without mirror', 'inside', 'inside without mirror', 'under', 'lava')


def mix(a, b, t):
    return [x + (y - x) * t for x, y in zip(a, b)]


def lean(picture):
    return [2 * x - 1 for x in picture[:3]]


def water(kind, n, at, look):
    """The pixel half once more. n: the numbers, by the names of the describing side. at: the place as seen from the eye. look(name,
    how): what the picture holds, `how` being what the spot does to where it is read. -> red, green, blue, alpha and what was read where."""
    level, far = math.hypot(*at[:2]), math.sqrt(dot(at, at))
    eye, left = [-x / far for x in at], held(1 - level / 8192)
    faces, size = [0, 0, 1], 1
    if kind != 'far':
        wave = lean(look('waves', None))
        faces = [wave[0] * left ** 2, wave[1] * left ** 2, wave[2]]
    if kind == 'wading':
        ring = look('ring place', None)
        size = (n['ring size'] - 2 * math.hypot(ring[0] - .5, ring[1] - .5)) / max(n['ring size'], 1e-6)
        faces = mix(faces, lean(look('rings', None)), min(max(size, 0), .9) * n['ring share'])
    long = math.sqrt(dot(faces, faces))
    faces = [x / long for x in faces]
    up, inside = dot(eye, faces), kind.startswith('inside')
    mirrors = n['mirrors straight on'] + (1 - n['mirrors straight on']) * (1 - max(up, 0)) ** 5
    alpha = .75 + .25 * held((far - 1) / 400) if kind == 'under' else max(mirrors, n['least alpha'])
    depth = look('depth', None)
    if depth:
        dry = 1 - held((depth[0] - .2) / .35)
        alpha = (1 - dry ** 3) * (.25 * (1 - depth[0]) + alpha * depth[0])
    if size <= 0:
        alpha = 0

    aside, read = [0, 0], [0, 0, 0]
    if kind == 'lava':
        colour = mix(n['deep'], n['shallow'], held(2 * faces[1]))
    else:
        colour = mix(n['deep'], n['shallow'], max(-up if kind == 'under' else up, 0))
        back, tint, strength = [2 * up * a - b for a, b in zip(faces, eye)], n['mirror tint'], n['mirror strength']
        real = kind in ('near', 'shore', 'wading', 'far')
        if real:
            aside = [x * (4 + 2496 * min(level / 5000, 1)) for x in faces[:2]]
            colour = mix(colour, mix(tint, look('mirror', aside), strength), mirrors)
        elif kind == 'inside':
            read = [-x for x in back]
            colour = [a + mirrors * strength * b * (1 + b) * c for a, b, c in zip(colour, tint, look('mirror', read))]
        else:
            colour = [a + mirrors * strength * (b + (a - b) * strength) for a, b in zip(colour, tint)]
        if not inside and n['sun there'] > 0:
            bright = max(dot(back, n['way to the sun']), 0) ** n['sun power']
            colour = [a + bright * b for a, b in zip(colour, n['sun light'])]
        if not real:
            colour = [min(x, 1) for x in colour]
    own = [.1 * x for x in faces[:2]]
    if kind != 'far' and look('own picture', own):
        colour = mix(colour, look('own picture', own), n['share of own picture'] * left)
    colour = mix(colour, n['fog colour'], held((far - n['fog near']) / (n['fog far'] - n['fog near'])))
    if kind == 'lava':
        colour[0] *= 1 + .2 * left
    return colour, alpha, aside, own, read


def shader(case, compare):
    """For compare.draw: what comes in is what the vertex half gave, and then the picture place of the row."""
    n, pictures, kind = case['numbers'], compare.pictures(case), case['kind']

    def shade(values):
        at, screen, picture = values[:3], values[3:6], values[6:8]

        def place(name):
            one = n.get(name)
            if not one:
                return picture
            by = picture if one['from'] == 'picture place' else at
            return [a * b + c for a, b, c in zip(by, one['times'], one['plus'])]

        def waves():
            return [a + b for a, b in zip(place('wave place'), n.get('waves moved by', (0, 0)))]

        def look(name, how):
            if name == 'ring place':
                return picture
            if name not in pictures:
                return (.5, .5, 1) if name == 'waves' else None
            if name == 'mirror' and kind == 'inside':
                return compare.cave(pictures[name], how)
            if name == 'mirror':
                x, y, w = (screen[i] + sum(n['to screen'][r][k] * how[k] for k in (0, 1)) for i, r in enumerate((0, 1, 3)))
                read = (.5 + .5 * x / w, .5 + .5 * y / w)
            elif name == 'own picture':
                read = [a + b for a, b in zip(waves(), how)]
            else:
                read = {'waves': waves, 'depth': lambda: place('depth place'), 'rings': lambda: picture}[name]()
            return compare.read(pictures[name], read, name in case['repeats'])
        colour, alpha = water(kind, {'sun there': 0, **n}, at, look)[:2]
        return (*colour, alpha) if alpha > 0 else (0, 0, 0, 0)
    return shade


def drawn(program, folder, path):
    compare = comparing.load(folder)
    case, colours, places, values, _ = comparing.draw(program, path, 4)
    rows, at = bytes.fromhex(case['rows']), case['values']['picture place'][0]
    values = [[*v, *struct.unpack_from('<2f', rows, i * case['row_bytes'] + at)] for i, v in enumerate(values)]
    return [('card', *compare.judge(case, dots(case, colours))),
            ('by hand', *compare.judge(case, compare.draw(case, places, values, shader(case, compare)))),
            ('corners', *compare.corners(case, places))]


def points(program, folder, path):
    compare, every = comparing.load(folder), read(path)
    judged, first, results = [], 0, cut(run(program, 'points', path)[0], 10)
    for group in GROUPS:
        rest = iter(results[first:first + len(every[group])])
        first += len(every[group])

        def card(point):
            one = next(rest)
            if one[4] == 9:  # Nothing is drawn there, so nothing is read.
                return (*one[:4], point.get('mirror place moved', point.get('cave picture read towards')), point.get('own picture moved'))
            return (*one[:4], one[4:7] if group == 'inside' else one[4:6], one[7:9])

        def hand(point):
            at = [a - b for a, b in zip(point['place'], point['eye'])]
            colour, alpha, aside, own, read = water(group, point, at, lambda name, how: [point[name]] if name == 'depth' and name in point
                                                    else point.get(name))
            return (*colour, alpha, read if group == 'inside' else aside, own)
        judged += [('card', *compare.points(group, card)), ('by hand', *compare.points(group, hand))]
    return judged


def main(program, folder):
    draws = comparing.cases(folder)
    return comparing.judge([(points, program, folder, os.path.join(folder, 'water.json'))] + [(drawn, program, folder, p) for p in draws],
                           '%d draws and water.json' % len(draws))


if __name__ == '__main__':
    sys.exit(main(*comparing.words(__doc__)))
