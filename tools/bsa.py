"""Lists and unpacks files from the game's archives (.bsa, version 103), to study them outside this repository.

    python3 -I tools/bsa.py list ARCHIVE [PATTERN]
    python3 -I tools/bsa.py unpack ARCHIVE FOLDER [PATTERN]

PATTERN is matched against the whole path, such as 'trees\\*.spt', which is the default. The archive is only read.
Layout: https://en.uesp.net/wiki/Oblivion_Mod:BSA_File_Format [doc].
"""
import fnmatch
import os
import struct
import sys
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.realpath(__file__)))
FOLDER_NAMES, FILE_NAMES, COMPRESSED, BIG_ENDIAN = 0x1, 0x2, 0x4, 0x40
FLIP_COMPRESSION, SIZE_MASK = 0x40000000, 0x3FFFFFFF
MAX_SIZE = 256 << 20  # Far more than any file in the game; keeps a damaged archive from filling the memory.


class BadArchive(Exception):
    pass


def read(f, size):
    data = f.read(size)
    if len(data) != size:
        raise BadArchive('the archive ends too early')
    return data


def entries(f):
    """Yields (path, offset, stored size, is compressed) for every file, in the archive's order."""
    magic, version, start, flags, folders, files, _, names_size, _ = struct.unpack('<4s8I', read(f, 36))
    if magic != b'BSA\0' or version != 103:
        raise BadArchive('not an archive of version 103')
    if not flags & FOLDER_NAMES or not flags & FILE_NAMES or flags & BIG_ENDIAN:
        raise BadArchive('archive flags 0x%x are not supported' % flags)
    f.seek(start)
    counts = [struct.unpack('<QII', read(f, 16))[1] for _ in range(folders)]
    if sum(counts) != files:
        raise BadArchive('the folders do not add up to the number of files')
    found = []
    for count in counts:
        folder = read(f, read(f, 1)[0]).rstrip(b'\0').decode('cp1252')
        for _ in range(count):
            _, size, offset = struct.unpack('<QII', read(f, 16))
            found.append((folder, offset, size & SIZE_MASK, bool(flags & COMPRESSED) != bool(size & FLIP_COMPRESSION)))
    names = read(f, names_size).split(b'\0')
    if len(names) < files:
        raise BadArchive('too few file names')
    for (folder, offset, size, packed), name in zip(found, names):
        yield folder + '\\' + name.decode('cp1252'), offset, size, packed


def content(f, offset, size, packed):
    f.seek(offset)
    if size > MAX_SIZE:
        raise BadArchive('a file of %d bytes is too large' % size)
    data = read(f, size)
    if not packed:
        return data
    if size < 4:
        raise BadArchive('a compressed file without a size')
    full = struct.unpack_from('<I', data)[0]
    if full > MAX_SIZE:
        raise BadArchive('a file of %d bytes is too large' % full)
    # One byte more than promised, so that a longer stream is noticed too.
    plain = zlib.decompressobj().decompress(data[4:], full + 1)
    if len(plain) != full:
        raise BadArchive('a compressed file has another size than it says')
    return plain


def target(folder, path):
    parts = path.split('\\')
    if any(p in ('', '.', '..') or '/' in p or ':' in p for p in parts):
        raise BadArchive('unsafe path in the archive: %r' % path)
    return os.path.join(folder, *parts)


def main(args):
    unpack = len(args) in (3, 4) and args[0] == 'unpack'
    if not unpack and not (len(args) in (2, 3) and args[0] == 'list'):
        print(__doc__)
        return 2
    rest = args[3:] if unpack else args[2:]
    pattern = (rest[0] if rest else 'trees\\*.spt').lower()
    if unpack:
        out = os.path.realpath(args[2])
        if out == ROOT or out.startswith(ROOT + os.sep):
            print('Files of the game never go into this repository: choose a folder outside it.')
            return 2
    number = total = 0
    try:
        with open(args[1], 'rb') as f:
            for path, offset, size, packed in entries(f):
                if not fnmatch.fnmatchcase(path.lower(), pattern):
                    continue
                place = f.tell()
                data = content(f, offset, size, packed)
                f.seek(place)
                if unpack:
                    name = target(out, path)
                    os.makedirs(os.path.dirname(name), exist_ok=True)
                    with open(name, 'wb') as o:
                        o.write(data)
                else:
                    print('%8d  %s' % (len(data), path))
                number += 1
                total += len(data)
    except (OSError, BadArchive, zlib.error, struct.error) as e:
        print('error: %s' % e)
        return 1
    print('%d files, %d bytes' % (number, total))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
