"""python3 -I tools/check_origin.py: every source file has a row in ORIGIN.md, and every row a file (AGENTS.md)."""
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SOURCE = ('.c', '.cc', '.cpp', '.h', '.hpp', '.inl', '.py', '.glsl', '.comp', '.vert', '.frag')


def main():
    listed = subprocess.run(['git', 'ls-files', '--cached', '--others', '--exclude-standard'], cwd=ROOT,
                            capture_output=True, text=True, check=True).stdout.splitlines()
    files = {f for f in listed if f.endswith(SOURCE) and os.path.exists(os.path.join(ROOT, f))}
    with open(os.path.join(ROOT, 'ORIGIN.md'), encoding='utf-8') as f:
        table = f.read().split('## The describing side')[0]
    rows = re.findall(r'^\| `([^`]+)` \|(.*)\|(.*)\|(.*)\|$', table, re.M)
    names = [r[0] for r in rows]
    bad = ['no row in ORIGIN.md: ' + f for f in sorted(files - set(names))]
    bad += ['row without a file: ' + n for n in names if n not in files]
    bad += ['more than one row: ' + n for n in sorted({n for n in names if names.count(n) > 1})]
    bad += ['empty column: ' + r[0] for r in rows if not all(c.strip() for c in r[1:])]
    print('\n'.join(bad) if bad else 'origin: %d source files, all on record' % len(files))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
