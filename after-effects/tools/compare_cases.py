"""python3 -I after-effects/tools/compare_cases.py PROGRAM FOLDER: draws the recorded steps of the describing side on the graphics card, puts the
single points of light.json through the shaders, and lets the compare.py there judge them. PROGRAM is after_effects_case, FOLDER the one with
compare.py, light.json and cases. The recordings come from the game and are not in this repository."""
import array
import glob
import importlib.util
import json
import math
import os
import subprocess
import sys
import tempfile

# In the order in which after_effects_case gives them.
GROUPS = ('night sight', 'average', 'bright part', 'mix', 'older bright part', 'hit', 'hit, after a while', 'menu',
          'local map')


def load(folder):
    spec = importlib.util.spec_from_file_location('after_effects', os.path.join(folder, 'compare.py'))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def run(program, *words):
    done = subprocess.run([program, *words], capture_output=True, text=True)
    if done.returncode:
        sys.exit('%s: %s' % (words[1], done.stderr.strip()))


def floats(path):
    values = array.array('f')
    with open(path, 'rb') as f:
        values.frombytes(f.read())
    return values


def draw(program, compare, case, folder):
    """The whole picture is drawn, with the recorded piece in its own place and its edge going on around it."""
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
    given, result = os.path.join(folder, 'given'), os.path.join(folder, 'result')
    made = case['made']
    with open(given, 'w', encoding='utf-8') as f:
        json.dump({'effect': case['effect'], 'numbers': case['numbers'], 'made': made['whole'], 'begin': begin,
                   'pictures': pictures}, f)
    run(program, 'draw', given, result)
    values, wide = floats(result), made['whole'][0]
    got = {}
    for y in range(made['y'], made['y'] + made['height']):
        for x in range(made['x'], made['x'] + made['width']):
            at = 4 * (y * wide + x)
            got[x, y] = tuple(values[at:at + 3])
    return compare.judge(case, got)


def points(program, compare, path, folder):
    result = os.path.join(folder, 'points')
    run(program, 'points', path, result)
    values = floats(result)
    each = iter([tuple(values[i:i + 4]) for i in range(0, len(values), 4)])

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
    return [compare.light(group, one) for group in GROUPS]


def main(program, folder):
    compare, draws = load(folder), 0
    with tempfile.TemporaryDirectory() as temporary:
        results = points(program, compare, os.path.join(folder, 'light.json'), temporary)
        for path in sorted(glob.glob(os.path.join(folder, 'cases', '*.json'))):
            with open(path, encoding='utf-8') as f:
                results.append(draw(program, compare, json.load(f), temporary))
            draws += 1
    bad = 0
    for good, text in results:
        bad += not good
        print('good ' if good else 'WRONG', text)
    print('%d cases and light.json, %d wrong' % (draws, bad))
    return 1 if bad or not draws else 0


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    sys.exit(main(*(os.path.abspath(a) for a in sys.argv[1:])))
