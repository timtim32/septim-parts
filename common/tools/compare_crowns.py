"""python3 -I common/tools/compare_crowns.py THINGS FOLIAGE FOLDER: draws the single points of crown-shadow-more.json, for the shadow of tree
crowns on things, bodies and bark, on the graphics card and judges them. THINGS and FOLIAGE are the programs things_case and foliage_case, FOLDER
is the one of the describing side. The points come from the game and are not in this repository."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import comparing
import crowns
from comparing import cut, read, run

MOST = .02  # That a colour may be off, as a part of the brightest of its three.


def colours(kind, points, mine):
    worst, bad = 0, 0
    for point, got in zip(points, mine):
        want = point['colour out']
        off = max(abs(a - b) for a, b in zip(got, want)) / max(.01, *map(abs, want))
        worst, bad = max(worst, off), bad + (not off <= MOST)
    return 'crowns', not bad and len(mine) == len(points) > 0, '%-30s %d points, %d wrong; at most %.2f %% off' % (kind, len(points), bad, 100 * worst)


def judge(things, foliage, path):
    every, judged = read(path), []
    mine = cut(run(things, 'crowns', path)[0], 7)
    for kind in dict.fromkeys(p['kind'] for p in every['light']):
        own = [i for i, p in enumerate(every['light']) if p['kind'] == kind]
        judged.append(colours(kind, [every['light'][i] for i in own], [mine[i][:3] for i in own]))
    of = {'trunk': iter(cut(run(foliage, 'crowns', path)[0], 7))}
    others = iter(mine[len(every['light']):])
    each = [next(of.get(p['kind'], others), None) for p in every['places']]
    for kind in dict.fromkeys(p['kind'] for p in every['places']):
        own = [i for i, p in enumerate(every['places']) if p['kind'] == kind and each[i]]
        judged.append(crowns.places(kind, [every['places'][i] for i in own], [each[i] for i in own]))
    return judged


def main(things, foliage, folder):
    path = os.path.join(folder, 'crown-shadow-more.json')
    return comparing.judge([(judge, things, foliage, path)], 'crown-shadow-more.json')


if __name__ == '__main__':
    sys.exit(main(*comparing.words(__doc__)))
