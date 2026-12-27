"""Holds what the archives and records parts read from the files of a game you own against this reader, which shares no code
with them.

    python3 -I tools/files/compare.py GAME_FILES archive ARCHIVE...
    python3 -I tools/files/compare.py GAME_FILES things MAIN_FILE

GAME_FILES is the program built from GameFiles.cpp. Archives are read by tools/bsa.py. Prints only counts and the first
differences.
"""
import importlib.util
import os
import struct
import subprocess
import sys
import zlib

HERE = os.path.dirname(os.path.realpath(__file__))
THINGS = {b'REFR': 0, b'ACHR': 1, b'ACRE': 2}


def of_archive(name):
    spec = importlib.util.spec_from_file_location('bsa', os.path.join(HERE, '..', 'bsa.py'))
    bsa = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(bsa)
    with open(name, 'rb') as lists, open(name, 'rb') as data:
        for path, offset, size, packed in bsa.entries(lists):
            data.seek(offset)
            # An empty file has its size and nothing packed behind it, which is no whole stream.
            empty = packed and size == 4 and data.read(4) == b'\0\0\0\0'
            plain = b'' if empty else bsa.content(data, offset, size, packed)
            yield '%08x %d %s' % (zlib.crc32(plain), len(plain), path.lower())


def fields(data):
    at, large = 0, None
    while at < len(data):
        kind, size = struct.unpack_from('<4sH', data, at)
        at += 6
        size = size if large is None else large
        large = struct.unpack_from('<I', data, at)[0] if kind == b'XXXX' else None
        if kind != b'XXXX':
            yield kind, data[at:at + size]
        at += size


def record(data, at):
    size, flags = struct.unpack_from('<II', data, at + 4)
    plain = data[at + 20:at + 20 + size]
    return fields(zlib.decompress(plain[4:]) if flags & 0x40000 else plain)


def text(value):
    return value.split(b'\0')[0].decode('cp1252')


def hexes(value):
    return ' '.join('%x' % v for v in struct.unpack('<%dI' % (len(value) // 4), value))


def colour(value):
    return '%d,%d,%d' % tuple(value[:3])


def room_line(number, f):
    line = 'room %x %d %s|%s' % (number, f[b'DATA'][0], text(f.get(b'EDID', b'')), text(f.get(b'FULL', b'')))
    if b'XCLL' in f:
        light = f[b'XCLL']
        line += ' %s %s %s %s' % (colour(light), colour(light[4:]), colour(light[8:]), hexes(light[12:20]))
        line += ' %d %d %s' % (struct.unpack_from('<ii', light, 20) + (hexes(light[28:]),))
    return line


def thing_line(kind, number, flags, f, room_of):
    parent = f.get(b'XESP', bytes(8))
    line = 'thing %x %d %x %s %s %s' % (number, THINGS[kind], flags, hexes(f[b'NAME']), hexes(f[b'DATA']),
                                        hexes(f.get(b'XSCL', struct.pack('<f', 1))))
    line += ' %d %s %d' % (flags >> 11 & 1, hexes(parent[:4]), parent[4] & 1)
    if b'XTEL' in f:
        door = struct.unpack_from('<I', f[b'XTEL'])[0]
        line += ' to %x %x %s' % (door, room_of.get(door, 0), hexes(f[b'XTEL'][4:]))
    if b'XLOC' in f:
        lock = f[b'XLOC']
        line += ' lock %d %s %d' % (lock[0], hexes(lock[4:8]), lock[-4] >> 2 & 1)
    return line


def base_line(number, kind, f):
    model = f.get(b'MODL', b'')
    if kind in (b'ARMO', b'CLOT'):
        model = f.get(b'MOD2', model)
    line = 'base %x %s %s|%s|%s' % (number, kind.decode(), text(f.get(b'EDID', b'')), text(f.get(b'FULL', b'')), text(model))
    line += ' %d' % (f[b'FNAM'][0] if kind == b'DOOR' else 0)
    if kind == b'LIGH':
        lamp = f[b'DATA']
        seconds, radius = struct.unpack_from('<iI', lamp)
        beam = lamp[16:24] if len(lamp) == 32 else struct.pack('<ff', 1, 90)
        line += ' lamp %d %d %s %s %s %s' % (seconds, radius, colour(lamp[8:]), hexes(lamp[12:16]), hexes(beam),
                                             hexes(f.get(b'FNAM', struct.pack('<f', 1))))
    return line


def of_main_file(name):
    with open(name, 'rb') as f:
        data = f.read()
    # Rooms and things in the order of the file, and what they are afterwards.
    rows, places, room_of = [], {}, {}
    ends, at, room = [], 0, 0
    while at < len(data):
        while ends and at >= ends[-1][0]:
            ends.pop()
        kind, size, flags, number = struct.unpack_from('<4sIII', data, at)
        if kind == b'GRUP':
            ends.append((at + size, number == 6))
            at += 20
            continue
        if kind == b'CELL':
            room = number
            rows.append((kind, at, flags, number))
        elif kind in THINGS:
            rows.append((kind, at, flags, number))
            room_of[number] = room
        else:
            places[number] = (kind, at)
        at += 20 + size
    bases = set()
    for kind, at, flags, number in rows:
        f = dict(record(data, at))
        if kind == b'CELL':
            yield room_line(number, f)
        else:
            bases.add(struct.unpack('<I', f[b'NAME'])[0])
            yield thing_line(kind, number, flags, f, room_of)
    for number in sorted(bases):
        kind, at = places[number]
        yield base_line(number, kind, dict(record(data, at)))


def same(program, way, name, expected):
    run = subprocess.Popen([program, way, name], stdout=subprocess.PIPE)
    count = wrong = 0
    for row in run.stdout:
        ours, other = row.decode('cp1252').rstrip('\r\n'), next(expected, 'nothing')
        count += 1
        if ours != other:
            wrong += 1
            if wrong <= 3:
                print('part:   %s\nreader: %s' % (ours, other))
    missing = sum(1 for _ in expected)
    good = run.wait() == 0 and wrong == 0 and missing == 0 and count > 0
    print('%s: %d lines, %d differ, %d missing: %s' % (os.path.basename(name), count, wrong, missing,
                                                       'the same' if good else 'NOT THE SAME'))
    return good


def main(args):
    if len(args) < 3 or args[1] not in ('archive', 'things'):
        print(__doc__)
        return 2
    archive = args[1] == 'archive'
    good = [same(args[0], 'files' if archive else 'things', name, of_archive(name) if archive else of_main_file(name))
            for name in args[2:]]
    return 0 if all(good) else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
