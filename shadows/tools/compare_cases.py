"""python3 -I shadows/tools/compare_cases.py PROGRAM FOLDER: draws the recorded draws of the describing side on the graphics
card, and lets its compare.py judge them. PROGRAM is shadows_case, FOLDER holds compare.py, cases and pictures. Leaves are
left out: those are in the part foliage. The recordings come from the game and are not in this repository."""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../common/tools'))
import comparing
from comparing import read


def places(case):
    at = case['values'].get('picture place')
    rows = bytes.fromhex(case['rows'])
    return at and [struct.unpack_from('<2f', rows, i * case['row_bytes'] + at[0]) for i in range(case['vertices'])]


def seen(program, folder, path):
    compare = comparing.load(folder)
    case, depth, corners, _, said = comparing.draw(program, path, 1, what=None)
    depth, beside = [d[0] for d in depth], int(said.rsplit(':', 1)[1].split()[0])
    return [('card', *compare.judge(case, depth)), ('corners', *compare.corners(case, corners)),
            ('worked out', *compare.judge(case, compare.draw(case, corners, places(case), folder))),
            ('beside', beside == 0, '%d pixels beside the piece' % beside)]


def main(program, folder):
    draws = [p for p in comparing.cases(folder) if read(p)['shape'] != 'leaves']
    return comparing.judge([(seen, program, folder, p) for p in draws], '%d draws' % len(draws))


if __name__ == '__main__':
    sys.exit(main(*comparing.words(__doc__)))
