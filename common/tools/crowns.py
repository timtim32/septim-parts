"""What the comparisons of ground, grass, things and bark share for the shadow of tree crowns."""
import os

from comparing import cut, load, read, run

NEAR = 1e-4  # How far the place in a picture may be off.
EDGE = 1 / 256  # Of the pictures that tell their place: there they cannot.


def left(case, compare, pictures):
    """-> a function that gives what is left of the red, green and blue of the sun, for a place and the ones a pixel to the right and
    below. Worked out slowly, in the words of BEHAVIOUR.md."""
    crowns = case['numbers'].get('crown shadow')
    if not crowns:
        return lambda *places: [1] * 3
    (west, south), size, sway, every = (crowns[k] for k in ('corner', 'size', 'sway', 'repeats every'))

    def look(*places):
        mask = compare.read(pictures['crown mask'], *([(x - west) / size, 1 - (y - south) / size] for x, y in places), 1, False)[0]
        pattern = compare.read(pictures['crown pattern'], *([(x + sway[0]) / every, (y + sway[1]) / every] for x, y in places))
        return [1 + crowns['strength'] * mask * (p - 1) for p in pattern[:3]]
    return look


def places(group, points, mine):
    """Where both pictures are read: `mine` has it from the fourth number on."""
    worst, looked, bad = 0, 0, 0
    for point, got in zip(points, mine):
        for name, seen in (('place in pattern', got[3:5]), ('place in mask', got[5:7])):
            for want, there in zip(point[name], seen):
                if EDGE < want % 1 < 1 - EDGE and (name != 'place in mask' or 0 < want < 1):
                    off = abs(there + EDGE / 2 - want % 1)
                    worst, looked, bad = max(worst, off), looked + 1, bad + (off > NEAR)
    return 'crowns', not bad and looked > 0, '%-10s %d places in the pictures, %d wrong; at most %.6f off' % (group, looked, bad, worst)


def points(program, folder, group):
    """The single points of crown-shadow.json: their colour, and where both pictures are read."""
    path = os.path.join(folder, 'crown-shadow.json')
    mine = cut(run(program, 'crowns', path)[0], 7)
    each = iter(mine)
    judged = [('crowns', *load(folder).light(group, lambda _: next(each)[:3], path))]
    judged.append(places(group, read(path)[group], mine))
    return judged
