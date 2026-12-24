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
world.others = &whoIsWho;                          // Which bodies are persons and animals, and who gives way.

Person person;                                     // Or with a Settings of another size.
person.SetDown({x, y, z});

Ask ask;
ask.speed = {speedX, speedY, 0};
const Outcome& now = person.Step(world, ask, seconds);
```

- **One `Person` for each person**, small and without anything shared, so several threads may each do some, as long as nobody changes the
  world meanwhile. The world is only read.
- **The program starts Jolt**: with `septim::jolt::Start()` of [common/jolt](../common/jolt), as [bodies](../bodies) does, or in its own way.
- **With `bodies`** `physics` is the `Physics()` of its world. Zones are in there too, and `everythingButHimself` must leave them out: they are sensors. The body with which
  others meet him is a driven one. [This test](../common/jolt/tests/TestTogether.cpp) shows it.
- **Lengths are game units.** `World::unit` says how long one is in Jolt.
- A long frame is done in pieces of a 60th of a second.
- **Others meet him as a body** in the world that the game moves with him: `Person::BodyForOthers`, a radius of 20 for a person and 51 for an
  animal. When `Outcome::pushes` names one, the game adds `Outcome::push` to the `Ask::push` of that one's next step.
- **What moves by itself** moves first, as a kinematic body, and then the persons.
- **Whether somebody swims** the game decides: 100 deep he begins, 95 deep he stands again.
- **A blow from above**: only what goes sideways in a knock counts.
- **Set down** he is at that place to the unit, and at the first step after it he is let out of what he is inside of, if anything. So whatever stands
  there must be in the world by then. Where room is hard to find that takes some steps more; until then he stands still and does nothing that is asked. With a speed he is in the air: a saved game can go on in the middle of a fall. How long he had already fallen too fast
  is not known then, and does not count for damage.
- **Out of the water** he jumps with `Ask::jump` while his place is less than 35 under `Ask::surface`; `Outcome::mayJump` says so. While he rises,
  `Ask::swims` does not count.
- **What is long** may turn less far than asked, when a wall is in the way: `Outcome::heading` says how it stands. Set it down with its heading.

## How it works

He is three shapes. A cylinder, narrower at the top, goes sideways and finds walls; it begins a step above his feet, so lower things do not stop
it. A cone on its tip goes down and finds the ground: on the edge of a step it touches sooner than its tip does, which lifts him before he is there. A
wide flat disc says whether something still carries him when the cone touches nothing.

What carries him he remembers as a point on that body, so it takes him along whichever way it goes. An animal that is broad for its feet narrows below, or it
could not stand on a slope; a long one is three such rounds in a row and stands on two feet.

On stairs whose treads are less deep than he is wide, his body meets a step that is still one or two further on. When there is a tread before that step which
he can reach, and the stair is no steeper than 24 high and 12 deep, he is lifted over it.

On ground that is too steep he slides down and may not jump. Where something holds him there he may, but no higher than from the place where he last stood
well; and where that does not help, he goes back to that place, through what holds him. So nobody stays in a crevice, and nobody climbs a cliff from notch to notch.

Who is inside something is let out at the first step after he was set down, and later when he is in it for half a second and cannot get out sideways. From his middle,
lines go out in 50 directions, and he goes to the nearest place on them where he has room, has ground under him and can go on. His middle may only go through what it is in,
and out of that once; anything else on the line ends it. So he does not come out on the other side of a wall or a floor. A rock can be a bare skin of triangles that touches him
nowhere. He is inside such a skin when lines to all sides and up come out of it once more than they go in. A house of which all triangles face the wrong way
would look the same. One step looks at a limited number of places, and the next one goes on from there. Who was set down behind the wall of a room or under the ground sees most surfaces from behind, and comes back through the one that is nearest. Who swims
is only let out when he cannot move.

**Nobody stays on somebody else.** Who comes down on somebody who stands, or is squeezed between that one and a wall, looks for the nearest place beside him with room, and
rather where he wants to go. He slides there at 200 a second, or as fast as he wants to go that way; meanwhile only things stop him, and for 0.3 s that one's back holds him up. After 0.8 s he
goes where he wants again, through everybody, until he is out. The same happens to who stands for a second in a corner that somebody closes. Where one side is
open, somebody who stands is as firm as a wall.

Out of somebody who came to stand in him he goes at most 240 a second, and with what he runs himself no more than 14 units in a frame of a 30th. Out of a thing, such as a
door, he goes at once.

Jolt's own classes for characters are not used. They hold a person up in another way at edges and on steps, and those are what the
limits are about.

## Sizes

A `Shape` as it comes is a person. These gave the measured limits of others:

| | `radius` | `ahead` | `feet` | `step` | `tip` | `leans` |
|---|---|---|---|---|---|---|
| Rat | 51 | 0 | 0 | 26 | 14 | yes |
| Wolf | 51 | 0 | 0 | 30 | 14 | yes |
| Ogre | 51 | 0 | 0 | 40 | 14 | no |
| Horse | 40 | 78 | 60 | 28.7 | 2 | yes |

How broad a horse is was not measured, nor how big other animals are: see questions 5 and 13 in [QUESTIONS.md](QUESTIONS.md).

## Build

Jolt is not in this repository, and [common/jolt](../common/jolt/CMakeLists.txt) finds it. Give one of these, or the part is left out:

| | |
|---|---|
| a target `Jolt` in the project around it | is used as it is |
| `-DSEPTIM_JOLT=folder` | a folder with `Jolt/` in it |
| `-DSEPTIM_FETCH_JOLT=ON` | gets it from GitHub |

It is made for commit `cf702b3f421e90f82c8310b0d1691bbc30db87b5`.

## Checked

- The tests use places made up in the test. Each is walked through at 30, 60 and 144 frames a second and at uneven frames from a 240th to a
  tenth of a second.
- `tools/compare.py` walks 372 measured routes again, each at three rates, and compares them with today's game. The measurements are not in
  this repository.

What the comparison says now of 1116 tracks. "Same" means within the difference that today's game has with itself, and a little:

| | Tracks | Same | Differ | Reach something else |
|---|---|---|---|---|
| Flat, gaps, ceilings, walls, corners | 180 | 175 | 5 | 0 |
| Steps, stairs, slopes | 366 | 191 | 174 | 1 |
| Edges, holes, jumps, ledges, falls | 354 | 209 | 143 | 2 |
| Doors, knocks, persons, animals | 216 | 121 | 95 | 0 |

- Most stairs and steps differ because he does not hop at the top.
- The one stair that reaches something else is a run down seven high steps at 30 frames, where he is a tenth of a second late at the bottom.
- Ledges differ because he does not hop on top, and because today's runner may stay hanging on an edge that is just too high. Here he
  comes down again.
- A walker who comes to a hole of 48 hangs stuck between both edges in today's game. Here he climbs out ahead. Those are the two among the holes. A runner gets
  over it in both.
- The tracks of animals end at a person who is not in the scene, and the last row counts that as a difference.
- Of 273 tracks through real places none reaches something else.
- One step of a person takes 2.4 to 3 microseconds on an Apple M-series, the time for reading and writing the files included.

`tools/WanderMain.cpp` lets people wander at random through a scene: they walk, run, jump, turn round and get knocks, at even and uneven frames up
to a tenth of a second. It says when somebody goes through a surface, is more than 2 deep in something for half a second, or comes nowhere for a second while
no direction leads him away.

| | Walks | Through a surface | More than 2 deep | Stuck |
|---|---|---|---|---|
| Persons in seven real places | 7,000 | 0 | 3 | 0 |
| Ogres in the same places | 7,000 | 0 | 3 | 0 |
| A horse outdoors | 1,000 | 0 | 0 | 0 |
| Persons in 150 made-up places | 44,700 | 0 | 2 | 0 |

- Those that are too deep lie pinched between two walls or rocks. Two of them were looked at and were 2 to 3 deep. Those
  in the made-up places are on their way back out of a crevice.
- A horse was not let loose indoors: none comes there, and it is too long for many rooms.
- Thirty persons together take 0.3 to 0.9 ms a frame on an Apple M5 Pro, and up to 1.3 in the slowest frame of a hundred. The most is for thirty in
  one spot outdoors. One person takes 0.002 to 0.014 ms.

With `set-down` at the end the same tool sets persons down where there is no room: up to 80 behind the first surface in some direction. In seven real places, 1,000 times each:

| | |
|---|---|
| Inside something | 5,216 |
| Then has room, and can go on | 5,214 |
| Of those, where most surfaces are seen from behind | 142, some of them on top of a ceiling |
| Stood well before, and was moved when set down again on that spot | 0 of 6,976 |
| Steps until he is out | 1 or 2 in the middle, 4 to 20 in the slowest of a hundred, 34 at most |
| Such a step | 0.2 to 0.4 ms in the middle, 0.7 to 2.5 in the slowest of a hundred, 4.1 at most |
| A step after it | 0.004 to 0.010 ms |

Two more trials were done with others, at 30, 60, 144 and uneven frames:

| | Before | Now |
|---|---|---|
| 6,912 falls on somebody beside a wall: hung over the floor for more than half a second | 356, up to 4.2 s | 0, at most 0.33 s |
| 240 fights of 25 s in a closed room with one to six others: the same | 138, up to 2.3 s | 0, at most 0.42 s |
| The furthest he went aside in a 30th of a second in those fights | 58.7 | 14.1 |
| A step in those fights | 0.011 ms, 0.46 at most | 0.007 ms, 0.51 at most |

These times were taken while the machine did other work. Out of a rock of some 30 triangles it takes 0.3 ms.

