"""python3 -I foliage/tools/compare_cases.py PROGRAM SHADOWS TREES FLAT: draws the recorded leaves, trunks and flat trees of the describing side
on the graphics card, and lets its compare.py judge them. PROGRAM is foliage_case; SHADOWS, TREES and FLAT are the folders of the shadows, of the
picture, and of trees that are one flat picture, each with compare.py, cases and pictures. The recordings come from the game and are not in this repository."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../common/tools'))
import comparing
from comparing import cut, dot, dots, run


def shadow(program, folder, path):
    compare = comparing.load(folder)
    case, depth, corners, places, said = comparing.draw(program, path, 1)
    depth, beside = [d[0] for d in depth], int(said.rsplit(':', 1)[1].split()[0])
    results = [('card', *compare.judge(case, depth)),
               ('worked out', *compare.judge(case, compare.draw(case, corners, [p[:2] for p in places], folder)))]
    if 'still' in case:
        # As moments() of compare.py: sixteen of them, with the same wind.
        n = case['numbers']
        moments = [comparing.draw(program, path, 1, [repr(m[k] - n[k]) for k in ('rock phase', 'rustle phase')])[2]
                   for m in compare.moments(case)]
        results.append(('swing', *compare.leaves(case, moments)[:2]))
    else:
        results += [('corners', *compare.corners(case, corners)), ('beside', beside == 0, '%d pixels beside the piece' % beside)]
    return results


def leaf(case, compare):
    """The pixel half of leaves once more, for compare.draw: what comes in is what the vertex half gave."""
    n, picture = case['numbers'], compare.pictures(case)['colour']
    sky, sun, lamp, fog = (n[k] for k in ('sky light', 'sun light', 'lamp light', 'fog colour'))

    def shade(at, right, below):
        colour = compare.read(picture, at, right, below)
        if colour[3] * 255 <= n['cut-off']:
            return None
        shade, direct, near, far, wrap, through = at[2:8]
        far = min(max(far, 0), 1)
        light = [sky[k] * shade + sun[k] * (direct + wrap + through * (1.15, 1, .45)[k]) + lamp[k] * near for k in range(3)]
        return tuple(colour[k] * light[k] * (1 - far) + fog[k] * far for k in range(3))
    return shade


def bark(case, compare):
    """The same for trunks."""
    n, pictures = case['numbers'], compare.pictures(case)
    sky, sun, lamp, fog, way, eye = (n[k] for k in ('sky light', 'sun light', 'lamp light', 'fog colour', 'sun way', 'eye'))

    def unit(a):
        return comparing.unit(a, 1e-8)

    def shade(at, right, below):
        colour, bump = (compare.read(pictures[k], at, right, below) for k in ('colour', 'bump'))
        bumped = unit([2 * x - 1 for x in bump[:3]])
        spot = at[4:7]

        def by(way):
            return dot(bumped, unit([dot(at[k:k + 3], way) for k in (7, 10, 13)]))
        direct = by(way)
        to = [a - b for a, b in zip(n['lamp place'], spot)]
        near = max(1 - dot(to, to) / n['lamp reach'] ** 2, 0) * max(by(unit(to)), 0) if any(lamp) else 0
        end = min(max(direct + .5, 0), 1)
        t = min(max((direct - .1) / .2, 0), 1)
        end += (1 - end) * t * t * (3 - 2 * t)
        between = unit([a + b for a, b in zip(unit([a - b for a, b in zip(eye, spot)]), way)])
        bright = max(by(between), 0) ** n['shine power'] * end * bump[3]
        far = min(max(at[3], 0), 1)
        light = [colour[k] * at[2] * (sky[k] + sun[k] * max(direct, 0) + lamp[k] * near) +
                 min(bright * n['shine light'][k], 1) for k in range(3)]
        return tuple(light[k] * (1 - far) + fog[k] * far for k in range(3))
    return shade


def seen(program, folder, path):
    compare = comparing.load(folder)
    case, colours, places, values, _ = comparing.draw(program, path)  # Recorded is only a piece of the picture.
    shade = (bark if case['shape'] == 'trunk' else leaf)(case, compare)
    results = [('card', *compare.judge(case, dots(case, colours))),
               ('worked out', *compare.judge(case, compare.draw(case, places, values, shade)))]
    if 'corners' in case:
        results.append(('corners', *compare.corners(case, places)))
    return results


def points(program, folder, path):
    compare, light = comparing.load(folder), iter(cut(run(program, 'light', path)[0], 3))
    leaves = compare.light('leaves', lambda point: next(light))
    good, text = compare.light('trunk', lambda point: next(light))
    # A smooth end of the shine may put four of its points elsewhere.
    return [('light', *leaves), ('light', good or int(text.split(' points, ')[1].split()[0]) <= 4, text)]


def flat(case, compare):
    """The pixel half of trees that are one flat picture."""
    n, picture = case['numbers'], compare.pictures(case)['colour']

    def shade(at, right, below):
        colour = compare.read(picture, at, right, below)
        if not colour[3] > at[6]:
            return None
        far = comparing.held(at[2])
        return tuple(colour[k] * (n['sky light'][k] + at[3 + k]) * (1 - far) + n['fog']['colour'][k] * far for k in range(3))
    return shade


def flat_seen(program, folder, path):
    compare = comparing.load(folder)
    case, colours, places, values, _ = comparing.draw(program, path)
    return [('card', *compare.judge(case, dots(case, colours))),
            ('worked out', *compare.judge(case, compare.draw(case, places, values, flat(case, compare)))),
            ('corners', *compare.corners(case, places))]


def flat_points(program, folder, path):
    compare, each = comparing.load(folder), iter(cut(run(program, 'light', path)[0], 8))

    def give(_):
        point = next(each)
        return point[:4], point[4], point[5:]
    return [('light', *compare.light(group, give)) for group in ('far trees', 'tree card')]


def main(program, shadows, trees, flats):
    work = [(shadow, program, shadows, p) for p in comparing.cases(shadows, 'leaves-')]
    work += [(seen, program, trees, p) for p in comparing.cases(trees)]
    work.append((points, program, trees, os.path.join(trees, 'light.json')))
    work += [(flat_seen, program, flats, p) for p in comparing.cases(flats)]
    work.append((flat_points, program, flats, os.path.join(flats, 'light.json')))
    return comparing.judge(work, '%d draws and two times light.json' % (len(work) - 2))


if __name__ == '__main__':
    sys.exit(main(*comparing.words(__doc__)))
