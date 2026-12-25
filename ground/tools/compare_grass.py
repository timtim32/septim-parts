"""python3 -I ground/tools/compare_grass.py PROGRAM FOLDER: draws the recorded grass of the describing side on the graphics card, and lets
its compare.py judge it. PROGRAM is grass_case, FOLDER the one of the page, with compare.py, light.json, crown-shadow.json, cases and
pictures. The recordings come from the game and are not in this repository."""
import os
import sys

sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../common/tools')]
import comparing
import crowns
from comparing import cut, dots, run


def shader(case, compare):
    """The pixel half once more, for compare.draw: what comes in is what the vertex half gave."""
    n, pictures = case['numbers'], compare.pictures(case)
    sun_left = crowns.left(case, compare, pictures)

    def shade(at, right, below):
        look = compare.read(pictures['colour'], at, right, below, repeat=False)
        if not look[3] > case['cut-off'] or at[2] <= 0:
            return None
        sun = [a * b for a, b in zip(at[4:7], sun_left(*(p[7:9] for p in (at, right, below))))]
        share = min(max(at[3], 0), 1) if n['fog'] else 0
        colour = [a * max(b + c, 0) for a, b, c in zip(look, n['sky light'], sun)]
        return tuple(a * (1 - share) + b * share for a, b in zip(colour, n['fog']['colour'])) if share else tuple(colour)
    return shade


def seen(program, folder, path):
    compare = comparing.load(folder)
    case, colours, places, values, _ = comparing.draw(program, path)
    return [('card', *compare.judge(case, dots(case, colours))),
            ('worked out', *compare.judge(case, compare.draw(case, places, values, shader(case, compare)))),
            ('corners', *compare.corners(case, places))]


def points(program, folder, path):
    each = iter(cut(run(program, 'light', path)[0], 8))

    def give(_):
        point = next(each)
        return point[:4], point[4:7], point[7]
    return [('light', *comparing.load(folder).light('grass', give))]


def main(program, folder):
    draws = comparing.cases(folder, 'grass')
    return comparing.judge([(points, program, folder, os.path.join(folder, 'light.json')), (crowns.points, program, folder, 'grass')] + [(seen, program, folder, p) for p in draws],
                           '%d draws of grass and its points' % len(draws))


if __name__ == '__main__':
    sys.exit(main(*comparing.words(__doc__)))
