"""python3 -I ground/tools/compare_grass.py PROGRAM FOLDER: draws the recorded grass of the describing side on the graphics card, and lets
its compare.py judge it. PROGRAM is grass_case, FOLDER the one of the page, with compare.py, light.json, cases and pictures. The recordings
come from the game and are not in this repository."""
import glob
import importlib.util
import json
import os
import struct
import subprocess
import sys
import tempfile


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


def shader(case, compare):
    """The pixel half once more, for compare.draw: what comes in is what the vertex half gave."""
    n, picture = case['numbers'], compare.pictures(case)['colour']

    def shade(at, right, below):
        look = compare.read(picture, at, right, below)
        if not look[3] > case['cut-off'] or at[2] <= 0:
            return None
        share = min(max(at[3], 0), 1) if n['fog'] else 0
        colour = [a * max(b + c, 0) for a, b, c in zip(look, n['sky light'], at[4:7])]
        return tuple(a * (1 - share) + b * share for a, b in zip(colour, n['fog']['colour'])) if share else tuple(colour)
    return shade


def seen(program, folder, path, temporary):
    compare = load(folder)
    with open(path, encoding='utf-8') as f:
        case = json.load(f)
    out = [os.path.join(temporary, n) for n in ('result', 'seen')]
    run(program, 'draw', path, *out)
    colours, corners = floats(out[0], 3), floats(out[1], 14)
    width = case['colours']['width']
    places, values = [c[:4] for c in corners], [c[4:] for c in corners]
    return [('card', *compare.judge(case, {(i % width, i // width): c for i, c in enumerate(colours) if c[0] >= 0})),
            ('worked out', *compare.judge(case, compare.draw(case, places, values, shader(case, compare)))),
            ('corners', *compare.corners(case, places))]


def main(program, folder):
    bad = 0
    with tempfile.TemporaryDirectory() as temporary:
        out = os.path.join(temporary, 'light')
        run(program, 'light', os.path.join(folder, 'light.json'), out)
        points = iter(floats(out, 8))

        def give(_):
            point = next(points)
            return point[:4], point[4:7], point[7]
        results = [('light', *load(folder).light('grass', give))]
        cases = sorted(glob.glob(os.path.join(folder, 'cases', 'grass*.json')))
        for path in cases:
            results += seen(program, folder, path, temporary)
    for what, good, text in results:
        bad += not good
        print('good ' if good else 'WRONG', '%-10s' % what, text, flush=True)
    print('%d draws of grass and its points, %d wrong' % (len(cases), bad))
    return 1 if bad or not cases else 0


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    sys.exit(main(*(os.path.abspath(a) for a in sys.argv[1:])))
