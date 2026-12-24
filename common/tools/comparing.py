"""What the tools share that let the compare.py of a describing side judge what a part draws. Those start with
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../common/tools'))
because python3 -I looks nowhere by itself."""
import concurrent.futures
import glob
import importlib.util
import json
import math
import os
import struct
import subprocess
import sys
import tempfile


def load(folder):
    """The compare.py of that folder, as a module"""
    spec = importlib.util.spec_from_file_location('compare', os.path.join(folder, 'compare.py'))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def read(path):
    with open(path, encoding='utf-8') as f:
        return json.load(f)


def cases(folder, begins=''):
    return sorted(glob.glob(os.path.join(folder, 'cases', begins + '*.json')))


def cut(values, each):
    return [values[i:i + each] for i in range(0, len(values), each)]


def floats(path):
    with open(path, 'rb') as f:
        data = f.read()
    return struct.unpack('<%df' % (len(data) // 4), data)


def run(program, what, path, files=1, words=()):
    """`program what path`, with the names of as many files behind it and then `words`; without `what` for a program that does one thing.
    -> the floats in each file, and what it said"""
    with tempfile.TemporaryDirectory() as temporary:
        out = [os.path.join(temporary, str(i)) for i in range(files)]
        done = subprocess.run([program, *([what] if what else []), path, *out, *words], capture_output=True, text=True)
        if done.returncode:
            sys.exit('%s: %s' % (path, done.stderr.strip()))
        return (*(floats(name) for name in out), done.stdout)


def draw(program, path, each=3, words=(), what='draw'):
    """A recorded draw. -> the case, the dots of its piece with `each` numbers, for each corner its place and what else the vertex half
    gives, and what the program said"""
    case = read(path)
    piece, seen, said = run(program, what, path, 2, words)
    corners = cut(seen, len(seen) * case['row_bytes'] * 2 // len(case['rows']))  # Two letters for a byte.
    return case, cut(piece, each), [c[:4] for c in corners], [c[4:] for c in corners], said


def dots(case, colours):
    """The dots of the piece that something was drawn on, by their place"""
    width = case['colours']['width']
    return {(i % width, i // width): c for i, c in enumerate(colours) if c[0] >= 0}


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def unit(a, least=1e-12):
    length = math.sqrt(max(dot(a, a), least))
    return [x / length for x in a]


def held(x):
    return min(max(x, 0), 1)


def call(work):
    return work[0](*work[1:])


def judge(work, text):
    """`work`: a function and its words each time, that gives (what, good, text) for all that it looked at. What is called "recorded"
    differs on purpose and does not count. `text`: the last line, for how many were wrong. -> for sys.exit"""
    bad = 0
    with concurrent.futures.ProcessPoolExecutor(3) as pool:
        for results in pool.map(call, work):
            for what, good, line in results:
                differs = what == 'recorded'
                bad += not good and not differs
                print('good ' if good else 'other' if differs else 'WRONG', '%-10s' % what, line, flush=True)
    print('%s, %d wrong' % (text, bad))
    return 1 if bad or len(work) < 2 else 0


def words(doc):
    """The words behind the name of a tool, as whole paths. `doc` tells in its first line how many it wants."""
    wants = sum(w.isupper() and w[0] != '-' for w in doc.split(':', 1)[0].split())
    if len(sys.argv) != 1 + wants:
        sys.exit(doc)
    return [os.path.abspath(a) for a in sys.argv[1:]]
