"""python3 -I make_cases.py: writes cases.json, small meshes with the bytes that must come out (BEHAVIOUR.md).

Made from the rules in BEHAVIOUR.md and made-up numbers only. Nothing here comes from the game or from the program that
the part replaces; whether that program follows the rules is checked in the game.
"""
import json
import os
import struct

FLOATS = {'1f': 1, '2f': 2, '3f': 3, '4f': 4}
FILL = {'colour': 1.0}


def value(mesh, part, name, form, i):
    """The bytes of one value of row i."""
    if name in ('weights', 'bones'):
        src, at = (part or {}).get(name), i
    else:
        src, at = mesh.get(name), part['vertices'][i] if part else i
    if form == '4b':
        got = list(src[at])[:4] if src else []
        return bytes(got + [0] * (4 - len(got)))
    n = FLOATS[form]
    got = [FILL.get(name, 0.0)] * n if src is None else (list(src[at]) + [0.0] * n)[:n]
    return struct.pack('<%df' % n, *got)


def rows(mesh, layout, part=None):
    count = len(part['vertices']) if part else mesh['in use']
    return b''.join(value(mesh, part, *v, i) for i in range(count) for v in layout)


def plain_rows(mesh):
    """Rule 13: a mesh without a layout."""
    out = b''
    for i in range(mesh['in use']):
        out += struct.pack('<3f', *mesh['place'][i])
        if 'normal' in mesh:
            out += struct.pack('<3f', *mesh['normal'][i])
        if 'colour' in mesh:
            r, g, b, a = (round(min(max(c, 0.0), 1.0) * 255.0) for c in mesh['colour'][i])
            out += bytes((b, g, r, a))
        sets = [k for k in ('picture %d' % n for n in range(8)) if k in mesh]
        for k in sets:
            out += struct.pack('<2f', *mesh[k][i])
        if not sets:
            out += struct.pack('<2f', 0, 0)
    return out


def numbers(first, n, count):
    """Numbers that a float holds exactly, all different."""
    return [[first + i * 0.5 + j * 0.0625 for j in range(n)] for i in range(count)]


def mesh(count, names, in_use=None):
    sizes = {'place': 3, 'normal': 3, 'tangent': 3, 'colour': 4, 'picture 0': 2, 'picture 1': 2, 'extra 0': 3,
             'extra 1': 3, 'extra 2': 4, 'extra 3': 4}
    m = {n: numbers(10.0 * (k + 1), sizes[n], count) for k, n in enumerate(names)}
    m['in use'] = count if in_use is None else in_use
    return m


COMMON = [('place', '3f'), ('normal', '3f'), ('colour', '4f'), ('picture 0', '2f'), ('extra 0', '3f'),
          ('extra 1', '3f')]
BODY = [COMMON[0], ('weights', '3f'), ('bones', '4b')] + COMMON[1:]
ALL = ['place', 'normal', 'colour', 'picture 0', 'extra 0', 'extra 1']


def main():
    cases = []

    def add(name, rule, m, layout, part=None, **more):
        out = plain_rows(m) if layout is None else rows(m, layout, part)
        count = len(part['vertices']) if part else m['in use']
        cases.append({'name': name, 'rule': rule, 'mesh': m, 'layout': layout, 'part': part,
                      'row size': len(out) // count if count else 0, 'rows': out.hex(), **more})

    add('the common layout', 1, mesh(4, ALL), COMMON)
    add('another order', 1, mesh(3, ALL), list(reversed(COMMON)))
    add('only what the layout asks', 2, mesh(3, ALL), [('place', '3f'), ('picture 0', '2f')])
    add('fewer numbers asked than there are', 3, mesh(3, ALL), [('place', '3f'), ('colour', '3f')])
    add('more numbers asked than there are', 3, mesh(3, ALL), [('place', '4f'), ('picture 0', '3f')])
    body = mesh(6, ALL)
    for n, name in ((4, 'four'), (3, 'three'), (2, 'two'), (1, 'one')):
        w = [[(k + 1) / 16.0 + i / 64.0 for k in range(n)] for i in range(4)]
        b = [[(i * 4 + k) % 18 for k in range(n)] for i in range(4)]
        add('a body part, weights per vertex: %s' % name, 4, body, BODY,
            {'vertices': [5, 0, 3, 3], 'weights': w, 'bones': b})
    add('fewer vertices in use than there are', 9, mesh(5, ALL, 2), COMMON)
    add('no vertices in use', 9, mesh(5, ALL, 0), COMMON)
    old = mesh(3, ALL)
    new = {**old, 'colour': numbers(90.0, 4, 3), 'place': numbers(95.0, 3, 3)}
    changed = dict(old, colour=new['colour'])
    add('only the colours are made again', 10, new, COMMON, changed=['colours'], before=rows(old, COMMON).hex())
    cases[-1]['rows'] = rows(changed, COMMON).hex()   # the new places were not named, so the old ones stay
    add('no colours: filled with 1', 12, mesh(3, [n for n in ALL if n != 'colour']), COMMON)
    add('no normals: filled with 0', 12, mesh(3, [n for n in ALL if n != 'normal']), COMMON)
    flat = mesh(3, ['place', 'normal', 'picture 0', 'picture 1'])
    flat['colour'] = [[0.0, 0.25, 0.5, 1.0], [1.5, -1.0, 0.125, 0.75], [1.0, 1.0, 1.0, 0.0]]
    add('without a layout', 13, flat, None)
    add('without a layout or pictures', 13, mesh(2, ['place']), None)
    here = os.path.dirname(os.path.abspath(__file__))
    with open(os.path.join(here, 'cases.json'), 'w') as f:
        json.dump(cases, f, indent=1)
    print(len(cases), 'cases')
    for c in cases:
        print('%-40s rule %2d  row %3d  bytes %d' % (c['name'], c['rule'], c['row size'], len(c['rows']) // 2))


if __name__ == '__main__':
    main()
