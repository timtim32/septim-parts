"""Holds what the archives and records parts read from the files of a game you own against this reader, which shares no code
with them.

    python3 -I tools/files/compare.py GAME_FILES archive ARCHIVE...
    python3 -I tools/files/compare.py GAME_FILES things GAME...
    python3 -I tools/files/compare.py GAME_FILES forms GAME...

GAME_FILES is the program built from GameFiles.cpp. GAME is a data file that builds on no other, or a folder with all of its data files.
This reader knows no partial records and no two masters: no file of the game has them. Archives are read by tools/bsa.py. Prints only counts and the first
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
    line = 'room %x %d %s|%s' % (number, f.get(b'DATA', b'\0')[0], text(f.get(b'EDID', b'')), text(f.get(b'FULL', b'')))
    if b'XCLL' in f:
        light = f[b'XCLL']
        line += ' %s %s %s %s' % (colour(light), colour(light[4:]), colour(light[8:]), hexes(light[12:20]))
        line += ' %d %d %s' % (struct.unpack_from('<ii', light, 20) + (hexes(light[28:]),))
    return line


def thing_line(kind, number, flags, f, off, known, room_of):
    parent = f.get(b'XESP', bytes(8))
    line = 'thing %x %d %x %x %s %s' % (number, THINGS[kind], flags, known(f[b'NAME']), hexes(f[b'DATA']),
                                        hexes(f.get(b'XSCL', struct.pack('<f', 1))))
    line += ' %d %x %d' % (off, known(parent), parent[4] & 1)
    if b'XTEL' in f:
        door = known(f[b'XTEL'])
        line += ' to %x %x %s' % (door, room_of(door), hexes(f[b'XTEL'][4:]))
    if b'XLOC' in f:
        lock = f[b'XLOC']
        line += ' lock %d %x %d' % (lock[0], known(lock[4:]), lock[-4] >> 2 & 1)
    none, one = bytes(4), b'\1\0\0\0'
    line += ' of %x %x %d many %d %d' % (known(f.get(b'XOWN', none)), known(f.get(b'XGLB', none)),
                                         *struct.unpack('<i', f.get(b'XRNK', none)),
                                         *struct.unpack('<i', f.get(b'XCNT', one)), b'ONAM' in f)
    return line


def base_line(number, kind, f, lines):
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
    line += ' %d' % (kind in (b'ALCH', b'INGR') and f[b'ENIT'][4] >> 1 & 1)
    for what, count in lines:
        line += ' %x*%d' % (what, abs(count))
    return line


class File:
    def __init__(self, path):
        with open(path, 'rb') as f:
            self.data = f.read()
        self.name = os.path.basename(path)
        self.master = self.data[8] & 1
        self.builds_on = [text(v).lower() for k, v in record(self.data, 0) if k == b'MAST']

    def known(self, number):
        """The number in the game of one in this file."""
        first, rest = number >> 24, number & 0xFFFFFF
        if first < len(self.row):
            return self.row[first] << 24 | rest
        return rest if rest < 0x800 else self.place << 24 | rest


def files_of(game):
    if not os.path.isdir(game):
        files = [File(game)]
    else:
        names = [n for n in os.listdir(game) if n[-4:].lower() in ('.esm', '.esp')]
        names = sorted(names, key=str.lower, reverse=True)
        names.sort(key=lambda n: os.stat(os.path.join(game, n)).st_mtime_ns)
        files = sorted((File(os.path.join(game, n)) for n in names), key=lambda f: not f.master)
    for place, one in enumerate(files):
        one.place = place
        one.row = [[f.name.lower() for f in files].index(name) for name in one.builds_on]
    return files


class Form:
    __slots__ = 'kind', 'flags', 'files', 'file', 'at', 'room', 'world', 'start'


def read_game(files):
    """All forms by number, as they are when every room has been visited, and which of them are there at the start."""
    forms, late = {}, []
    for file in files:
        data, at, ends, room, world = file.data, 20 + struct.unpack_from('<I', file.data, 4)[0], [], 0, 0
        while at < len(data):
            while ends and at >= ends[-1][0]:
                ends.pop()
            kind, size, flags, number = struct.unpack_from('<4sIII', data, at)
            if kind == b'GRUP':
                ends.append((at + size, number))
                at += 20
                continue
            here, at = at, at + 20 + size
            number = file.known(number)
            if kind == b'GMST':
                continue
            room = number if kind == b'CELL' else room
            world = number if kind == b'WRLD' else world
            new = Form()
            new.kind, new.flags, new.files, new.file, new.at, new.room, new.world = kind, flags, [], file, here, room, world
            new.start = not (file.master and any(kind_of in (4, 5, 9) for _, kind_of in ends))
            if new.start:
                lay(forms, number, new)
            else:
                late.append((number, new))
    for number, new in late:
        if number not in forms:
            lay(forms, number, new)
    return forms


def lay(forms, number, new):
    old = forms.get(number)
    if old is not None and old.kind != new.kind:
        return
    result = new
    if old is not None and new.flags & 0x20:
        result = old
    files = [] if new.file.master or old is None else old.files
    result.files = files if files[-1:] == [new.file.name] else files + [new.file.name]
    result.flags = new.flags | (old.flags & 1 if old is not None else 0) | (new.file.master or new.kind == b'CELL')
    forms[number] = result


def of_forms(game):
    for number, form in sorted(read_game(files_of(game)).items()):
        if form.start:
            yield '\t'.join(['%08X' % number, form.kind.decode(), '%X' % form.flags] + form.files)


def of_things(game):
    forms = read_game(files_of(game))

    def fields_of(form):
        return dict(record(form.file.data, form.at))

    # The things that are always there stand in one room for each world: they are given to the land under them.
    rooms, lands, keepers = {}, {}, set()
    for number, form in sorted(forms.items()):
        if form.kind == b'CELL':
            f = fields_of(form)
            inside = f.get(b'DATA', b'\0')[0] & 1
            rooms[number] = f, inside, []
            if not inside and form.flags & 0x400:
                keepers.add(number)
            elif not inside and b'XCLC' in f:
                lands[(form.world,) + struct.unpack('<ii', f[b'XCLC'])] = number
    under, parents = {}, {}
    for number, form in forms.items():
        if form.kind not in THINGS or form.flags & 0x20:
            continue
        rooms[form.room][2].append(number)
        if form.room in keepers:
            x, y = struct.unpack_from('<ff', fields_of(form)[b'DATA'])
            land = lands.get((forms[form.room].world, int(x // 4096), int(y // 4096)))
            if land is not None:
                under[number] = land
                rooms[land][2].append(number)

    def room_of(number):
        return under.get(number) or (forms[number].room if number in forms else 0)

    def off(number):
        form = forms[number]
        if number not in parents:
            value = fields_of(form).get(b'XESP')
            parents[number] = value and (form.file.known(struct.unpack_from('<I', value)[0]), value[4] & 1)
        if parents[number] and parents[number][0] in forms:
            parent, against = parents[number]
            return off(parent) ^ against
        return form.flags >> 11 & 1

    bases = set()
    for number, (f, _, things) in sorted(rooms.items()):
        yield room_line(number, f)
        for thing in sorted(things, key=lambda n: (forms[n].file.place, forms[n].at)):
            form, f = forms[thing], fields_of(forms[thing])

            def known(value, file=form.file):
                raw = struct.unpack_from('<I', value)[0]
                return raw if raw < 0x800 else file.known(raw)
            bases.add(known(f[b'NAME']))
            yield thing_line(form.kind, thing, form.flags, f, off(thing), known, room_of)
    for number in sorted(bases):
        form = forms[number]
        yield base_line(number, form.kind, fields_of(form),
                        [(form.file.known(what), count) for what, count in
                         (struct.unpack('<Ii', value) for kind, value in record(form.file.data, form.at)
                          if kind == b'CNTO')] if form.kind in (b'CONT', b'NPC_', b'CREA') else [])


def same(program, way, name, expected):
    run = subprocess.Popen([os.path.abspath(program), way, name], stdout=subprocess.PIPE)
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
    ways = {'archive': ('files', of_archive), 'things': ('things', of_things), 'forms': ('forms', of_forms)}
    if len(args) < 3 or args[1] not in ways:
        print(__doc__)
        return 2
    way, reader = ways[args[1]]
    good = [same(args[0], way, name, reader(name)) for name in args[2:]]
    return 0 if all(good) else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
