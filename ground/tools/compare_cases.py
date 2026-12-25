"""python3 -I ground/tools/compare_cases.py PROGRAM FOLDER: draws the recorded ground and far ground of the describing side on the graphics
card, and lets its compare.py judge them. PROGRAM is ground_case, FOLDER the one of the page, with compare.py, light.json,
crown-shadow.json, cases and pictures. The recordings come from the game and are not in this repository.

Here a layer covers the lamps and the glow of what lies below it. In the recordings it does not. So points and draws with lamps or with glow
are judged twice: as they were recorded ("recorded", which does not count), and with that one difference worked out and put in."""
import json
import math
import os
import struct
import sys
import tempfile

sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../common/tools')]
import comparing
import crowns
from comparing import cut, dot, dots, held, read, run, unit

GROUPS = ('ground', 'layers', 'lamps', 'glow', 'to-far', 'fog', 'far-ground')
LEAST = 1 / 510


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
    sun_left = crowns.left(case, compare, pictures)

    def far(at, right, below, scale=1, move=(0, 0)):
        def look(name, times=1):
            return compare.read(pictures[name], *([(m + x * scale) * times for m, x in zip(move, p)] for p in (at, right, below)))
        coarse = 'far ' if n.get('far blend') else ''
        return far_light(n, look(coarse + 'colour'), look(coarse + 'bump'), look('noise', 20)[0])

    def hills(at, right, below):
        return tuple(in_fog(n, far(at[:2], right[:2], below[:2]), held(at[2])))

    def ground(at, right, below):
        places = [p[:2] for p in (at, right, below)]
        out, more, weights, spot = [0] * 3, [0] * 3, [1, *at[21:]], at[6:9]
        ways = [at[15:18], at[18:21], at[9:12]]
        sun = [a * b for a, b in zip(n['sun light'], sun_left(*(p[6:8] for p in (at, right, below))))]
        for i in range(n['layers']):
            if weights[i] < LEAST:
                continue
            look = {k: compare.read(pictures['layer %d %s' % (i + 1, k)], *places)
                    for k in ('colour', 'bump', 'glow') if 'layer %d %s' % (i + 1, k) in pictures}
            way = faces(look['bump'])
            part = max(dot(way, at[12:15]), 0)
            light = [a + b * part for a, b in zip(n['sky light'], sun)]
            lamps, glow = lamp_light(n['lamps'], spot, ways, way), look.get('glow', [0] * 3)
            tint = [weights[i] * a * b for a, b in zip(look['colour'], at[3:6])]
            if game and i:
                more = [a + b * (c + d) for a, b, c, d in zip(more, tint, lamps, glow)]
                lamps = glow = [0] * 3
            out = [a * (1 - weights[i]) + b * (max(c + d, 0) + e) for a, b, c, d, e in zip(out, tint, light, lamps, glow)]
        out = [a + b for a, b in zip(out, more)]
        blend = n['far blend']
        if blend:
            share = held((math.dist(spot[:2], blend['centre']) - blend['begins']) / (blend['full'] - blend['begins']))
            if share > 0:
                over = far(*places, blend['per picture place'], blend['picture place'])
                out = [a * (1 - share) + b * share for a, b in zip(out, over)]
        return tuple(in_fog(n, out, held(at[2])))
    return hills if case['kind'] == 'far ground' else ground


def seen(program, folder, path):
    compare = comparing.load(folder)
    case, colours, places, values, _ = comparing.draw(program, path)
    data, each = bytes.fromhex(case['rows']), case['row_bytes'] // 4
    rows = [struct.unpack_from('<%df' % each, data, i) for i in range(0, len(data), 4 * each)]
    if case['kind'] == 'ground':
        values = [[*v, *value(case, r, 'right'), *value(case, r, 'up'),
                   *(min(w, 1) for w in (value(case, r, 'weights') if 'weights' in case['values'] else ()))] for v, r in zip(values, rows)]
    card = dots(case, colours)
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
    compare, every = comparing.load(folder), read(path)
    judged, first, results = [], 0, cut(run(program, 'light', path)[0], 3)
    with tempfile.TemporaryDirectory() as temporary:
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
    draws = [p for p in comparing.cases(folder) if not os.path.basename(p).startswith('grass')]
    return comparing.judge([(points, program, folder, os.path.join(folder, 'light.json')), (crowns.points, program, folder, 'ground')] + [(seen, program, folder, p) for p in draws],
                           '%d draws, light.json and crown-shadow.json' % len(draws))


if __name__ == '__main__':
    sys.exit(main(*comparing.words(__doc__)))
