"""Lets the measured cases of telekinesis go on in this part and compares them with today's game.

python3 -I bodies/tools/far.py PROGRAM MEASUREMENTS OUT

PROGRAM is bodies_cases, MEASUREMENTS the folder with the cases, OUT where the new ways go. Each number is taken from both ways by
the same rule, up to 0.6 second after the thing is let go: later it hits a wall that is no part of the case.
"""
import csv
import math
import pathlib
import subprocess
import sys

UNIT = 6.99904  # Game units in one of the scenes.
CASES = ("telebookthrow", "teleswordthrow", "teleboltthrow", "telebookdrop", "telesworddrop", "teleboltdrop")
AFTER = 36  # Steps. A little later what was dropped reaches the floor.


def read(path):
    """For each step the row of the first body, for each step in which it is held the wanted place, and the held point."""
    way, wanted, point = {}, {}, None
    lines = path.read_text().splitlines()
    for line in lines:
        if line.startswith("# hold"):
            v = line.split()
            wanted[int(v[2])] = [float(x) for x in v[4:7]]
            point = [float(x) for x in v[7:10]]
    for row in csv.DictReader(line for line in lines if not line.startswith("#")):
        if row["body"] == "0":
            way[int(row["step"])] = {k: float(v) for k, v in row.items()}
    return way, wanted, point


def size(row, name):
    return math.hypot(*(row[name + axis] for axis in "xyz"))


def numbers(way, wanted):
    """All of them are held at their middle, and that is the place in the rows."""
    steps = sorted(wanted)
    last = steps[-1]
    off = {k: math.dist(wanted[k], [way[k][a] for a in "xyz"]) for k in steps}
    moved = {k: math.dist(wanted[k], wanted[k - 1]) for k in steps[1:] if k - 1 in wanted}
    # The two quick moves of the wanted point: up, and round. Before them it only trembles, after them it drifts.
    quick = [k for k in moved if moved[k] > 3 and k > steps[0] + 5]
    ends = [0] + [i for i in range(1, len(quick)) if quick[i] - quick[i - 1] > 20] + [len(quick)]
    lift, turn = (quick[ends[i]:ends[i + 1]] for i in range(2))
    there = next(k for k in range(turn[-1], last) if off[k] < 3)
    held = [k for k in steps if k >= lift[0]]
    still = range(turn[0] - 6, turn[0])
    result = {
        "trails in the lift": max(off[k] for k in range(lift[0], lift[-1] + 1)),
        "trails in the turn": max(off[k] for k in range(turn[0], turn[-1] + 1)),
        "fastest": max(size(way[k], "v") for k in held),
        "there again, s": (there - turn[-1]) / 60,
        "hangs under": max(off[k] for k in still),
        "spin in the turn": max(size(way[k], "w") for k in range(turn[0], turn[-1] + 1)),
        "speed when let go": size(way[last + 1], "v"),
        "sideways 0.6 s later": math.hypot(way[last + AFTER]["vx"], way[last + AFTER]["vy"]),
        "fell in 0.6 s": way[last]["z"] - way[last + AFTER]["z"],
    }
    return result


def main():
    if len(sys.argv) != 4:
        print(__doc__)
        return 2
    program, measured, out = sys.argv[1], pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3])
    out.mkdir(parents=True, exist_ok=True)
    jobs = []
    for case in CASES:
        for rate in (30, 60, 144):
            path = measured / f"{case}-{rate}.csv"
            if path.exists():
                # The scene does not say how it is held.
                scene = out / f"{path.stem}.scene"
                way, wanted, point = read(path)
                first = way[max(wanted) + 1]
                # Without the step of gravity that is in it already.
                speed = (first["vx"], first["vy"], first["vz"] + 515 / 60) if case.endswith("throw") else (0, 0, 0)
                text = path.with_suffix(".scene").read_text(errors="replace")
                body = next(line for line in text.splitlines() if line.startswith("body")).split()[2]
                holds = [" ".join(["hold", str(k), body] + [repr(v / UNIT) for v in wanted[k] + point]) for k in sorted(wanted)]
                scene.write_text(text + "\n".join([""] + holds) + "\n")
                jobs.append((path.stem, way, wanted, speed))
    text = "".join(f"{out / name}.scene {out / name}.csv {max(wanted) + AFTER + 1} far {x} {y} {z}\n"
                   for name, _, wanted, (x, y, z) in jobs)
    (out / "list.txt").write_text(text)
    done = subprocess.run([program, str(out / "list.txt")]).returncode
    print("| Case | Number | Game | New |\n|---|---|---|---|")
    for name, way, wanted, _ in jobs:
        mine, _, _ = read(out / f"{name}.csv")
        new = numbers(mine, wanted)
        for what, value in numbers(way, wanted).items():
            print(f"| {name} | {what} | {value:.4g} | {new[what]:.4g} |")
    return done


if __name__ == "__main__":
    sys.exit(main())
