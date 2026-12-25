"""Lets the measured cases of loose things go on in this part and compares them with today's game.

python3 -I bodies/tools/compare.py PROGRAM MEASUREMENTS OUT [CASE[,CASE]]

PROGRAM is bodies_cases, MEASUREMENTS the folder with the scenes and the ways, OUT where the new ways go. Every number is taken
from both ways by the same rule. A case is a name without its frame rate; without one, all cases that this part can do.

A number counts as the same when the lowest, the middle and the highest of the new things lie within the spread of today's things,
made wider on both sides by the margin in NUMBERS: by the first, or by that share of the highest.
"""
import collections
import json
import math
import pathlib
import re
import statistics
import subprocess
import sys

STEP = 1 / 60
HAIR = 0.05  # Of a unit. A step that moves a thing less than this, or turns it less than so many radians, is no movement.
RATES = (30, 60, 144)
AT_ONCE = 3
UNIT = 6.99904  # Game units in one of the scenes.
CASES = ("plate", "sword", "plateslope", "swordslope", "barrel", "stack", "dropped", "bookarrow", "bookblade", "bookspell",
         "clotharrow", "clothblade", "clothspell", "rollslow",
         "hand", "handthrow", "handsword")
# Their scene begins before the blow, which is not in it.
STRUCK_LATER = ("clotharrow",)
DEAD = ("man", "deer", "rat", "manslope", "manstairs", "pushed", "deadbladetrunk", "deadarrowtrunk", "deadspelltrunk",
        "deadblasttrunk", "killblade", "killarrow", "killspell", "killblast", "deadhandtrunk", "deadhandhead",
        "deadhandfoot")
# Several bodies that are one thing, and hang.
TIED = ("hanging", "mace", "traplogs")
# In the folder arrows/ of the measurements: what bounced off something.
ARROWS = ("floor75", "floor45", "floor25", "floor12", "far200", "far600", "cloth", "lamp")
# In the folder traps/: held still by an animation, and let go in one step. In hanging/ the same stones hang in today's game.
TRAPS = ("swinglog", "bridge", "plank", "cavein")
HANGING = ("cavein", "cavein250", "cavein300", "cavein350", "cavein400", "cavein450")
OF_FOLDER = {"arrows": ARROWS, "traps": TRAPS, "hanging": HANGING}
HELD = 45  # Steps. Long enough to fall asleep, if that time would count.
BELOW = 1000  # What falls further went over the edge of the floor.
# Margin as a size and as a share: how far outside today's spread still looks the same.
NUMBERS = {
    "still after, s": (0.35, 0.2),
    "asleep after, s": (0.6, 0.2),
    "went": (6, 0.1),
    "fell": (1, 0.01),
    "bounce": (1.5, 0.15),
    "turned, rounds": (0.2, 0.2),
    "top speed": (5, 0.05),
    "top spin, rad/s": (3, 0.25),
    "lies high": (4, 0.1),
    "lies wide": (10, 0.1),
}


def rows(path, loose=False):
    """For each body the list of (step, place, turning, speed, spin, awake), or only from where the game lets it go."""
    ways = collections.defaultdict(list)
    heads = []
    for line in path.read_text().splitlines():
        if line.startswith("#"):
            heads.append(line)
        elif not line.startswith("step"):
            v = line.split(",")
            f = [float(x) for x in v[2:16]]
            if loose and v[16] == "6":  # Driven by the game: an arrow in flight, a trap that waits.
                continue
            ways[int(v[1])].append((int(v[0]), f[0:3], f[3:7], f[7:10], f[10:13], f[13] != 0))
    return ways, heads


def angle(a, b):
    """In radians between two turnings; the short way."""
    flat = min(1.0, abs(sum(x * y for x, y in zip(a, b))))
    if flat < 0.999:
        return 2 * math.acos(flat)
    sign = 1 if sum(x * y for x, y in zip(a, b)) >= 0 else -1
    return 2 * math.sqrt(sum((x - sign * y) ** 2 for x, y in zip(a, b)))


def numbers(way):
    first, last = way[0], way[-1]
    still = asleep = 0.0
    turned = 0.0
    hit = None
    for before, now in zip(way, way[1:]):
        moved, round_ = math.dist(before[1], now[1]), angle(before[2], now[2])
        turned += round_
        if moved > HAIR or round_ > HAIR / 10:
            still = (now[0] - first[0]) * STEP
        if now[5]:
            asleep = (now[0] - first[0] + 1) * STEP
        # Falling gets faster by 8.6 in each step; the first step that does not is the hit.
        if hit is None and before[3][2] < -20 and now[3][2] > before[3][2] + 4:
            hit = now[0]
    out = {
        "still after, s": still,
        "asleep after, s": asleep,
        "went": math.dist(first[1][:2], last[1][:2]),
        "fell": first[1][2] - last[1][2],
        "turned, rounds": turned / (2 * math.pi),
        "top speed": max(math.hypot(*r[3]) for r in way),
        "top spin, rad/s": max(math.hypot(*r[4]) for r in way),
    }
    if last[5]:  # Still awake at the end: when it would have come to rest nobody knows.
        del out["asleep after, s"], out["still after, s"]
    if hit is not None:
        # The first time it goes up after the hit, from its lowest place before that.
        low = high = None
        for r in way:
            if r[0] < hit:
                continue
            z = r[1][2]
            if low is None or (high is None and z <= low):
                low = z
            elif high is None or z > high:
                high = z
            elif z < high:
                break
        out["bounce"] = (high if high is not None else low) - low
    return out


def in_scene(scene):
    """The bodies in a scene: number, the thing that it belongs to, and whether it can move."""
    number, out = -1, []
    for line in scene.read_text(errors="replace").splitlines():
        if line.startswith("body"):
            number += 1
            out.append((number, line.split()[2], False))
        if line.startswith("weight"):
            out[-1] = (*out[-1][:2], True)
    return out


def as_one(ways):
    """The numbers of somebody dead, from the ways of all limbs."""
    each = [numbers(way) for way in ways]
    out = {name: max(one[name] for one in each) for name in ("still after, s", "asleep after, s")
           if all(name in one for one in each)}
    out |= {name: max(one[name] for one in each) for name in ("top speed", "top spin, rad/s")}
    out["turned, rounds"] = statistics.mean(one["turned, rounds"] for one in each)
    middle = lambda i: [statistics.mean(way[i][1][axis] for way in ways) for axis in range(3)]
    first, last = middle(0), middle(-1)
    out["went"] = math.dist(first[:2], last[:2])
    out["fell"] = first[2] - last[2]
    end = [way[-1][1] for way in ways]
    out["lies high"] = max(p[2] for p in end) - min(p[2] for p in end)
    out["lies wide"] = max(math.dist(a[:2], b[:2]) for a in end for b in end)
    return out


def scenes(measured, case, rate):
    """Each start of a case with the bodies it has: scene, and for each of its bodies which one it is in today's way."""
    name = f"{case}-{rate}"
    today, heads = rows(measured / f"{name}.csv", measured.name in OF_FOLDER)
    later = measured / "jolt" / f"{name}.scene.held"
    if not later.exists():
        later = measured / "jolt" / f"{name}.scene.later"
    whole = measured / f"{name}.scene"
    names = {}  # Reference -> bodies in today's way.
    for head in heads:
        found = re.match(r"# body (\d+) (\S+)", head)
        if found:
            names.setdefault(found[2], []).append(int(found[1]))
    if later.exists():
        return today, [(later, None)]
    if whole.exists():
        return today, [(whole, None)]
    starts = []
    for ref, bodies in names.items():
        one = measured / "jolt" / f"{name}.scene.{ref}.later.held"
        if not one.exists():
            one = measured / "jolt" / f"{name}.scene.{ref}.later"
        if not one.exists():
            one = measured / f"{name}.scene.{ref}"
        if one.exists():
            starts.append((one, bodies))
    return today, starts


def from_the_blow(scene, way, new):
    """The scene again, with its first body as it went just after it was struck. For a scene that begins before that."""
    settled = 60  # It falls onto the floor first.
    blow = max(range(settled, len(way)), key=lambda i: math.dist(way[i][3], way[i - 1][3]))
    _, middle, (x, y, z, w), speed, spin, _ = way[blow]
    turn = [[1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)],
            [2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)],
            [2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)]]
    lines = scene.read_text(errors="replace").splitlines()
    first = next(i for i, line in enumerate(lines) if line.startswith("body"))
    weight = next(i for i, line in enumerate(lines) if line.startswith("weight"))
    body, its = lines[first].split(), lines[weight].split()
    inside = [float(v) for v in its[9:12]]  # Where its middle is.
    at = [middle[a] / UNIT - sum(turn[a][b] * inside[b] for b in range(3)) for a in range(3)]
    lines[first] = " ".join(body[:-12] + [repr(turn[a][b]) for b in range(3) for a in range(3)] + [repr(v) for v in at])
    lines[weight] = " ".join(its[:-6] + [repr(v / UNIT) for v in speed] + [repr(v) for v in spin])
    new.write_text("\n".join(lines) + "\n")
    return new


def first_step(pairs):
    """Where today's things pass the start of the scene, all together: the step in which they are nearest to the new ones."""
    steps = min(len(old) for old, _ in pairs)
    return min(range(steps), key=lambda i: sum(math.dist(old[i][1], new[0][1]) for old, new in pairs))


def main():
    if len(sys.argv) not in (4, 5):
        print(__doc__)
        return 2
    program, measured, out = sys.argv[1], pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3])
    cases = sys.argv[4].split(",") if len(sys.argv) == 5 else OF_FOLDER.get(measured.name, CASES + DEAD + TIED)
    out.mkdir(parents=True, exist_ok=True)
    jobs, lines = [], []
    for case in cases:
        for rate in RATES:
            if not (measured / f"{case}-{rate}.csv").exists():
                continue
            today, starts = scenes(measured, case, rate)
            if case in ARROWS:  # What it hit is pushed, and the push is not in its scene.
                shot = {line.split()[3] for line in (measured / f"{case}-{rate}.arrows").read_text().splitlines()
                        if line.startswith("# met")}
                starts = [one for one in starts if one[0].name.split(".")[-1] in shot]
            for scene, bodies in starts:
                pairs = []  # Body in the scene, today's way.
                inside = in_scene(scene)
                if bodies is not None:
                    # A scene of one thing names its bodies in the order of the way; others may stand in it too.
                    inside = [one for one in inside if one[1] in scene.name]
                for i, (number, _, weight) in enumerate(inside):
                    other = number if bodies is None else (bodies[i] if i < len(bodies) else None)
                    if weight and len(today.get(other, ())) > 1:
                        pairs.append((number, today[other]))
                if case in STRUCK_LATER and pairs:
                    scene = from_the_blow(scene, pairs[0][1], out / scene.name)
                steps = max((len(way) for _, way in pairs), default=0)
                new = out / f"{scene.name}.csv"
                held = f" held {HELD}" if measured.name in ("traps", "hanging") else ""
                lines.append(f"{scene} {new} {steps}{held}\n")
                jobs.append((case, rate, new, pairs))
    # In a few programs beside each other, the longest cases spread over them.
    lines.sort(key=lambda line: -int(line.split()[2]))
    running = []
    for i in range(AT_ONCE):
        (out / f"list{i}.txt").write_text("".join(lines[i::AT_ONCE]))
        running.append(subprocess.Popen([program, str(out / f"list{i}.txt")]))
    done = max(one.wait() for one in running)

    table = collections.defaultdict(lambda: collections.defaultdict(list))
    for case, rate, new, pairs in jobs:
        if not new.exists():
            continue
        ways, _ = rows(new)
        pairs = [(way, ways[number]) for number, way in pairs if number in ways]
        start = first_step(pairs) if pairs else 0
        pairs = [(way[start:], mine[:len(way) - start]) for way, mine in pairs]
        both = [(numbers(way), numbers(mine)) for way, mine in pairs]
        if measured.name in ("traps", "hanging"):
            both = [(old, mine) for old, mine in both if max(old["fell"], mine["fell"]) < BELOW]
        if measured.name == "hanging":
            print(f"{case}-{rate}: {sum(old['fell'] < 1 for old, _ in both)} of {len(both)} stones hang in the game, "
                  f"{sum(mine['fell'] < 1 for _, mine in both)} here")
            both = [(old, mine) for old, mine in both if old["fell"] >= 1]
        if case in DEAD:
            both = [(as_one([way for way, _ in pairs]), as_one([mine for _, mine in pairs]))] if pairs else []
        for old, new in both:
            for who, numbered in ((rate, old), ("new", new)):
                for name, value in numbered.items():
                    if name != "bounce" or not case.startswith("hand"):  # The hand lifts it, so it says nothing.
                        table[case, name][who].append(value)
    same = total = 0
    result = {}
    text = ["| Case | Number | Game 30 | Game 60 | Game 144 | New | |", "|---|---|---|---|---|---|---|"]
    show = lambda v: " / ".join(f"{x:.4g}" for x in (min(v), statistics.median(v), max(v))) if v else "-"
    for (case, name), values in table.items():
        old = [v for rate in RATES for v in values[rate]]
        new = values["new"]
        size, share = NUMBERS[name]
        if old and new:
            margin = max(size, share * abs(max(old)))
            good = min(old) - margin <= min(new) and max(new) <= max(old) + margin
            total += 1
            same += good
        else:
            good = None
        text.append(f"| {case} | {name} | " + " | ".join(show(values[r]) for r in RATES) + f" | {show(new)} | "
                    + {True: "", False: "differs", None: ""}[good] + " |")
        result[f"{case}: {name}"] = {"game": old, "new": new, "same": good}
    (out / "compare.md").write_text("\n".join(text) + "\n")
    (out / "compare.json").write_text(json.dumps(result, indent=1))
    print("\n".join(text))
    print(f"{same} of {total} numbers the same")
    return done


if __name__ == "__main__":
    sys.exit(main())
