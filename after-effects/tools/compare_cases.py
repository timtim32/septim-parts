"""python3 -I after-effects/tools/compare_cases.py PROGRAM FOLDER: draws the recorded steps of the describing side on the graphics card, puts the
single points of light.json through the shaders, and lets the compare.py there judge them. PROGRAM is after_effects_case, FOLDER the one with
compare.py, light.json and cases. The recordings come from the game and are not in this repository."""
import array
import json
import math
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../common/tools'))
import comparing
from comparing import cut, read, run

# In the order in which after_effects_case gives them.
GROUPS = ('night sight', 'average', 'bright part', 'mix', 'older bright part', 'hit', 'hit, after a while', 'menu',
          'local map')


def draw(program, folder, path):
    """The whole picture is drawn, with the recorded piece in its own place and its edge going on around it."""
    compare, case = comparing.load(folder), read(path)
    with tempfile.TemporaryDirectory() as temporary:
        return [('step', *compare.judge(case, made(program, compare, case, temporary)))]


def made(program, compare, case, folder):
    beside, begin = case['beside'], [0, 0]
    if case['effect'].startswith('blur'):  # All that is read lies beside its spot by the same: then the place itself does.
        begin = beside['picture']
        assert beside.get('after down', begin) == begin
        beside = {}
    pictures = {}
    for name, p in case['pictures'].items():
        picture, (width, height) = compare.Picture(p, beside.get(name, (0, 0))), p['whole']
        out = array.array('f')
        for y in range(height):
            for x in range(width):
                # A small picture that is only read smoothly may be moved beforehand.
                near = p['x'] - 1 <= x <= p['x'] + p['width'] and p['y'] - 1 <= y <= p['y'] + p['height']
                colour = picture.read((x + .5) / width, (y + .5) / height) if near and any(picture.beside) else picture.at(x, y)
                out.extend((*colour, 1))
        path = os.path.join(folder, name)
        with open(path, 'wb') as f:
            out.tofile(f)
        pictures[name] = {'width': width, 'height': height, 'file': path}
    given, piece = os.path.join(folder, 'given'), case['made']
    with open(given, 'w', encoding='utf-8') as f:
        json.dump({'effect': case['effect'], 'numbers': case['numbers'], 'made': piece['whole'], 'begin': begin,
                   'pictures': pictures}, f)
    values, wide = run(program, 'draw', given)[0], piece['whole'][0]
    got = {}
    for y in range(piece['y'], piece['y'] + piece['height']):
        for x in range(piece['x'], piece['x'] + piece['width']):
            at = 4 * (y * wide + x)
            got[x, y] = tuple(values[at:at + 3])
    return got


def points(program, folder, path):
    compare, each = comparing.load(folder), iter(cut(run(program, 'points', path)[0], 4))

    def one(point):
        v = next(each)
        if 'average out' in point:
            return {'average out': v[:3]}
        if 'colour out' not in point:
            return {'shift': v[0], 'blur': v[1]}
        if 'glow' in point or 'share' in point:  # These steps cut what comes out, and the points do not.
            point['colour out'] = [min(max(x, 0), 1) for x in point['colour out']]
        got = {'colour out': v[:3]}
        if 'turned' in point:
            way = math.radians(point['turned'])
            for name, side in (('first place', 1), ('second place', -1)):
                got[name] = [min(max(a + side * point['shift'] * b, 0), 1)
                             for a, b in zip(point['place'], (math.sin(way), math.cos(way)))]
        return got
    return [('points', *compare.light(group, one)) for group in GROUPS]


def main(program, folder):
    steps = comparing.cases(folder)
    return comparing.judge([(points, program, folder, os.path.join(folder, 'light.json'))] + [(draw, program, folder, p) for p in steps],
                           '%d cases and light.json' % len(steps))


if __name__ == '__main__':
    sys.exit(main(*comparing.words(__doc__)))
