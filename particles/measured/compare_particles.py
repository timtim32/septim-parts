#!/usr/bin/env python3
"""Compares two sets of particle measurements (docs/particle-measurements.md).

    python3 -I toolchain/tools/compare_particles.py limits OUT.json A B [C ...]     the normal spread
    python3 -I toolchain/tools/compare_particles.py OLD NEW --limits OUT.json       is NEW within it?
    python3 -I toolchain/tools/compare_particles.py OLD NEW --differences           what one changed value did
    python3 -I toolchain/tools/compare_particles.py OLD NEW --same                  the same numbers, digit for digit?

A, B, OLD and NEW are files or folders with files of the same names. `limits` takes the same effects measured several
times by the same program with other seeds, and writes how far apart those lie at most. A comparison fails where two
means lie further apart than that and also further than --visible percent of the effect's own size, speed, number and so
on: what is smaller nobody sees.

Exit code 0: within the limits; 1: not; 2: nothing could be compared, with the reason.
"""
import argparse
import itertools
import json
import math
import os
import sys

# What a difference is held against: the largest value of these in the old effect, per group of quantities.
GROUPS = {
    'number': ('count',), 'cover': ('cover',), 'place': ('x', 'y', 'z', 'x_sd', 'y_sd', 'z_sd'),
    'speed': ('vx', 'vy', 'vz', 'speed', 'speed_sd'), 'size': ('size', 'size_sd'),
    'colour': ('r', 'g', 'b', 'a', 'a_sd'), 'turning': ('spin',), 'life': ('age', 'age_sd', 'life', 'life_sd'),
}
FEWEST = 10     # runs with particles that a mean needs before it says anything
MARGIN = 1.15   # a new measurement may lie this much further apart than the old ones did among each other
FIVE = 5.0      # the least limit in standard errors, when the limits were made from few measurements


class Bad(Exception):
    pass


def load(path):
    try:
        with open(path) as f:
            m = json.load(f)
        if m['format'] != 'septim-particles' or m['version'] != 1:
            raise Bad('%s is no septim-particles file of version 1' % path)
        for s in m['systems']:
            for group in GROUPS.values():
                for q in group:
                    if any(len(s['quantities'][q][k]) != len(m['moments']) for k in ('mean', 'sd')):
                        raise Bad('%s: %s has another number of moments' % (path, q))
        return m
    except (OSError, ValueError, KeyError, TypeError) as e:
        raise Bad('%s cannot be read: %s %s' % (path, type(e).__name__, e))


def files(path):
    if not os.path.isdir(path):
        return {os.path.basename(path): path}
    return {n: os.path.join(path, n) for n in sorted(os.listdir(path))
            if n.endswith('.json') and n not in ('jobs.json', 'cases.json')}


def pairs(a, b):
    """[(name, file, file)]: by name, or the two files when both are files."""
    if not os.path.isdir(a) and not os.path.isdir(b):
        return [(os.path.basename(a), a, b)], []
    fa, fb = files(a), files(b)
    return [(n, fa[n], fb[n]) for n in fa if n in fb], sorted(set(fa) ^ set(fb))


def largest(values):
    return max((abs(v) for v in values if v is not None), default=0.0)


def scales(s):
    q = {k: v['mean'] for k, v in s['quantities'].items()}
    apart = [math.sqrt(sum(v * v for v in at)) for at in zip(q['x_sd'], q['y_sd'], q['z_sd']) if None not in at]
    reach = [max(v) - min(v) for v in ([x for x in q[k] if x is not None] for k in 'xyz') if v]
    size = largest(q['size'])
    return {'number': largest(q['count']), 'cover': largest(q['cover']),
            'place': max([1.0, size + max(apart, default=0.0)] + reach), 'speed': max(1.0, largest(q['speed'])),
            'size': size, 'colour': 1.0, 'turning': largest(q['spin']), 'life': largest(q['life'])}


def moments(m):
    """Moment number by second, without the steps right after an event: those differ with the step."""
    return {round(k['t'], 4): i for i, k in enumerate(m['moments']) if not k.get('after')}


def differences(old, new):
    """Yields (system, group, quantity, second, old, new, percent of the effect's own, standard errors)."""
    if len(old['systems']) != len(new['systems']):
        raise Bad('%d systems against %d' % (len(old['systems']), len(new['systems'])))
    at_old, at_new = moments(old), moments(new)
    both = sorted(set(at_old) & set(at_new))
    if not both:
        raise Bad('no moment in common')
    for a, b in zip(old['systems'], new['systems']):
        scale = scales(a)
        for group, quantities in GROUPS.items():
            for q in quantities:
                qa, qb = a['quantities'][q], b['quantities'][q]
                for t in both:
                    i, j = at_old[t], at_new[t]
                    runs = ('runs_2' if q.endswith('_sd') else 'runs_1') if q not in ('count', 'cover') else None
                    na = a[runs][i] if runs else old['setup']['runs']
                    nb = b[runs][j] if runs else new['setup']['runs']
                    ma, mb = qa['mean'][i], qb['mean'][j]
                    if ma is None or mb is None or runs and min(na, nb) < FEWEST:
                        continue
                    error = math.sqrt(((qa['sd'][i] or 0.0) ** 2) / na + ((qb['sd'][j] or 0.0) ** 2) / nb)
                    apart = abs(mb - ma)
                    percent = 100.0 * apart / scale[group] if scale[group] else (0.0 if apart < 1e-6 else 1e9)
                    # Six digits are written, so below that there is no difference to divide by.
                    errors = 0.0 if percent < 1e-3 else apart / error if error else 1e9
                    yield a['name'], group, q, t, ma, mb, percent, errors


def measured_limits(folders, visible):
    """{group: standard errors}: the furthest apart that measurements of the same program lie, where it can be seen."""
    limits = dict.fromkeys(GROUPS, 0.0)
    fixed, compared = {}, 0
    for a, b in itertools.combinations(folders, 2):
        found, _ = pairs(a, b)
        for name, fa, fb in found:
            compared += 1
            old, new = load(fa), load(fb)
            if old['setup']['seed'] == new['setup']['seed']:
                raise Bad('%s and %s have the same seed, so they show no spread' % (fa, fb))
            for system, group, q, t, ma, mb, percent, errors in differences(old, new):
                if errors >= 1e9:
                    fixed.setdefault('%s: %s of %s' % (name, q, system), (t, ma, mb))
                else:
                    limits[group] = max(limits[group], errors)
    if not compared:
        raise Bad('no effect in common')
    return {'format': 'septim-particle-limits', 'version': 1, 'compared': compared, 'visible': visible,
            'standard_errors': {k: round(max(FIVE, v * MARGIN), 3) for k, v in limits.items()},
            'measured': {k: round(v, 3) for k, v in limits.items()},
            'without_spread_yet_different': {k: list(v) for k, v in sorted(fixed.items())}}


def compare(old, new, limits, visible, same=False):
    """{group: worst}, {group: number outside}, number compared."""
    worst, outside, count = {}, {}, 0
    if same and (old['systems'], old['moments']) != (new['systems'], new['moments']):
        outside['anything'] = 1
    for system, group, q, t, ma, mb, percent, errors in differences(old, new):
        count += 1
        over = percent > visible and errors > limits[group]
        rank = (over, percent if errors > limits[group] else 0.0, percent)
        if group not in worst or rank > worst[group][0]:
            worst[group] = (rank, {'system': system, 'quantity': q, 'second': t, 'old': ma, 'new': mb,
                                   'percent': round(percent, 2), 'standard_errors': round(min(errors, 1e9), 2),
                                   'outside': over})
        outside[group] = outside.get(group, 0) + over
    if not count:
        raise Bad('no moment has enough runs with particles in both')
    return {k: v[1] for k, v in worst.items()}, {k: v for k, v in outside.items() if v}, count


def main():
    if sys.argv[1:2] == ['limits']:
        p = argparse.ArgumentParser(prog='compare_particles.py limits')
        p.add_argument('out')
        p.add_argument('measurements', nargs='+')
        p.add_argument('--visible', type=float, default=3.0)
        a = p.parse_args(sys.argv[2:])
        if len(a.measurements) < 2:
            p.error('the spread needs two measurements or more')
        limits = measured_limits(a.measurements, a.visible)
        with open(a.out, 'w') as f:
            json.dump(limits, f, indent=1)
        print('%d comparisons of the same program with itself, in standard errors:' % limits['compared'])
        for k, v in limits['measured'].items():
            print('  %-8s apart at most %5.2f, limit %5.2f' % (k, v, limits['standard_errors'][k]))
        if limits['without_spread_yet_different']:
            print('  %d quantities have no spread within a measurement but differ between them'
                  % len(limits['without_spread_yet_different']))
        return 0
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('old')
    p.add_argument('new')
    p.add_argument('--limits', help='made by `limits`; without it %g standard errors' % FIVE)
    p.add_argument('--visible', type=float, help='percent of the effect\'s own value that nobody sees (default 3)')
    p.add_argument('--differences', action='store_true', help='say what differs, and never fail for it')
    p.add_argument('--same', action='store_true', help='any difference fails: the same program with the same seed')
    p.add_argument('--json', help='write the result to a file, or - for the output')
    a = p.parse_args()
    limits, visible = dict.fromkeys(GROUPS, FIVE), 3.0
    if a.limits:
        with open(a.limits) as f:
            made = json.load(f)
        if made.get('format') != 'septim-particle-limits':
            raise Bad('%s is no file with limits' % a.limits)
        limits, visible = made['standard_errors'], made['visible']
    visible = visible if a.visible is None else a.visible
    if a.same:
        limits, visible = dict.fromkeys(GROUPS, -1.0), 0.0
    found, alone = pairs(a.old, a.new)
    if not found:
        raise Bad('no effect in common')
    result = {'compared': 0, 'failed': 0, 'only_in_one': alone, 'effects': {}}
    for name, fa, fb in found:
        try:
            worst, outside, count = compare(load(fa), load(fb), limits, visible, a.same)
        except Bad as e:
            result['failed'] += 1
            result['effects'][name] = {'passed': False, 'error': str(e)}
            print('FAIL %s: %s' % (name, e), file=sys.stderr)
            continue
        result['compared'] += 1
        result['failed'] += bool(outside)
        result['effects'][name] = {'passed': not outside, 'numbers': count, 'outside': outside, 'worst': worst}
        if a.json == '-':
            continue
        print('%s %s' % ('differs' if outside and a.differences else 'FAIL' if outside else 'ok  ', name))
        for group in outside:
            if group not in worst:
                print('     the numbers are not the same')
                continue
            w = worst[group]
            print('     %-8s %4d numbers, worst %s of %s at %.2f s: %g -> %g (%.1f%%, %s standard errors)' % (
                group, outside[group], w['quantity'], w['system'], w['second'], w['old'], w['new'], w['percent'],
                'no spread, so' if w['standard_errors'] >= 1e9 else '%.1f' % w['standard_errors']))
    result['passed'] = not result['failed'] and not alone
    if a.json == '-':
        print(json.dumps(result))
    else:
        for name in alone:
            print('only in one of the two: ' + name)
        print('%d effects compared, %d outside the limits' % (result['compared'], result['failed']))
        if a.json:
            with open(a.json, 'w') as f:
                json.dump(result, f, indent=1)
    if not result['compared']:
        return 2
    return 0 if result['passed'] or a.differences else 1


if __name__ == '__main__':
    try:
        sys.exit(main())
    except Bad as e:
        print(e, file=sys.stderr)
        sys.exit(2)
