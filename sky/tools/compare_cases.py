"""python3 -I sky/tools/compare_cases.py PROGRAM SKY: draws the recorded draws of the sky, the rain and the snow on the graphics card, puts
the single points of sky.json through the shaders, and lets the compare.py of the describing side judge them. PROGRAM is sky_case, SKY the
folder with compare.py, sky.json, cases and pictures. The recordings come from the game and are not in this repository."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../common/tools'))
import comparing
from comparing import cut, run


def draw(program, folder, path):
    compare = comparing.load(folder)
    case, piece, corners, _, _ = comparing.draw(program, path, 4)
    width = case['colours']['width']
    pixels = {(i % width, i // width): c for i, c in enumerate(piece)}
    return [('card', *compare.judge(case, pixels)), ('corners', *compare.corners(case, corners))]


def points(program, folder, path):
    compare, each = comparing.load(folder), iter(cut(run(program, 'points', path)[0], 7))

    def one(point):
        v = next(each)
        return (*v[:4], v[4:])
    return [('points', *compare.points(group, one)) for group in ('colours', 'pictures', 'stars', 'drops')]


def main(program, folder):
    draws = comparing.cases(folder)
    return comparing.judge([(points, program, folder, os.path.join(folder, 'sky.json'))] + [(draw, program, folder, p) for p in draws],
                           '%d draws and sky.json' % len(draws))


if __name__ == '__main__':
    sys.exit(main(*comparing.words(__doc__)))
