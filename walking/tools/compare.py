"""Walks all routes of the measurements with the new step and compares them with today's game.

python3 -I walking/tools/compare.py PROGRAM MEASUREMENTS OUT [TEXT[,TEXT]]

PROGRAM is walking_routes, MEASUREMENTS the folder with routes.json, the scenes, the tracks and compare_walking.py. The new tracks go
to OUT. With TEXT only the routes with that in their name.
"""
import json
import pathlib
import subprocess
import sys


def main() -> int:
    if len(sys.argv) not in (4, 5):
        print(__doc__)
        return 2
    program, measured, out = sys.argv[1], pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3])
    only = sys.argv[4:]
    out.mkdir(parents=True, exist_ok=True)
    routes = json.loads((measured / "routes.json").read_text())
    # Together by scene, so that each is read once.
    order = sorted(routes.items(), key=lambda route: route[1]["scene"])
    lines = [f"{name} {route['scene']} {rate}\n" for name, route in order for rate in route["today"]]
    (out / "routes.txt").write_text("".join(lines))
    subprocess.run([program, str(measured), str(out), *only], check=True)
    script = measured / "compare_walking.py"
    if not script.exists():
        script = measured.parent / "compare_walking.py"
    compare = [sys.executable, "-I", str(script), str(out), "--today", str(measured)]
    return subprocess.run(compare + (["--only", only[0]] if only else [])).returncode


if __name__ == "__main__":
    sys.exit(main())
