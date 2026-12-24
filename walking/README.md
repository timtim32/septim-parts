# Walking

How a person goes through the world: along walls, up steps and slopes, over edges and through the air. It asks
[Jolt Physics](https://github.com/jrouwe/JoltPhysics) what is in the way, and decides the rest itself.

- [BEHAVIOUR.md](BEHAVIOUR.md): what it must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

## Use

```cpp
#include "septim/walking/Person.h"

using namespace septim::walking;

World world;                                       // Once, or anew each frame: it only points to things.
world.query = &physics.GetNarrowPhaseQuery();
world.bodies = &physics.GetBodyLockInterface();
world.layers = &whatStopsPersons;                  // Filters of Jolt: the game says who stops whom.
world.filter = &everythingButHimself;

Person person;                                     // Or with a Settings of another size.
person.SetDown({x, y, z});

const Outcome& now = person.Step(world, {{speedX, speedY, 0}, jumpHeight}, seconds);
```

- **One `Person` for each person**, small and without anything shared, so several threads may each do some, as long as nobody changes the
  world meanwhile. The world is only read.
- **The program starts Jolt itself**: its allocator, factory and types.
- **Lengths are game units.** `World::unit` says how long one is in Jolt.
- A long frame is done in pieces of a 60th of a second.

## How it works

He is three shapes. A cylinder, narrower at the top, goes sideways and finds walls; it begins a step above his feet, so lower things do not stop
it. A cone on its tip goes down and finds the ground: on the edge of a step it touches sooner than its tip does, which lifts him before he is there. A
wide flat disc says whether something still carries him when the cone touches nothing.

Jolt's own classes for characters are not used. They hold a person up in another way at edges and on steps, and those are what the
limits are about.

## Build

Jolt is not in this repository. Give one of these, or the part is left out:

| | |
|---|---|
| a target `Jolt` in the project around it | is used as it is |
| `-DSEPTIM_JOLT=folder` | a folder with `Jolt/` in it |
| `-DSEPTIM_FETCH_JOLT=ON` | gets it from GitHub |

It is made for commit `cf702b3f421e90f82c8310b0d1691bbc30db87b5`.

## Checked

- The tests use places made up in the test. Each is walked through at 30, 60 and 144 frames a second and at uneven frames from a 240th to a
  tenth of a second.
- `tools/compare.py` walks 321 measured routes again, each at three rates, and compares them with today's game. The measurements are not in
  this repository.

What the comparison says now of 963 tracks. "Same" means within the difference that today's game has with itself, and a little:

| | Tracks | Same | Differ | Reach something else |
|---|---|---|---|---|
| Flat, gaps, ceilings, walls, corners | 180 | 175 | 5 | 0 |
| Steps, stairs, slopes | 258 | 150 | 107 | 1 |
| Edges, holes, jumps, ledges, falls | 312 | 190 | 122 | 0 |
| Doors, knocks, persons, animals | 213 | 83 | 120 | 10 |

- Most stairs and steps differ because he does not hop at the top.
- The one stair that reaches something else is a run down seven high steps at 30 frames, where he is a tenth of a second late at the bottom.
- Ledges differ because he does not hop on top, and because today's runner may stay hanging on an edge that is just too high. Here he
  comes down again.
- The last row is not finished: it comes in later steps.
- One step of a person takes 1.7 microseconds on an Apple M-series, the time for reading and writing the files included.
