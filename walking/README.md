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
world.fronts = &whatIsAFront;                      // Only where each triangle is there twice, as with `bodies`.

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
- **An animal** has its own size: `Settings::shape = Shape::Of(halfBreadth, length)`, with the two numbers the game knows of it, its own
  scale counted in. Who goes upright has no length.
- **Others meet him as a body** in the world that the game moves with him: `Person::BodyForOthers`, with a radius of 20 for a person and
  with its shape for an animal. That one is as long as the animal is, so the game turns it along with `Outcome::heading`. When `Outcome::pushes` names one, the game adds `Outcome::push` to the `Ask::push` of that one's next step.
- **What moves by itself** moves first, as a kinematic body, and then the persons.
- **Whether somebody swims** the game decides: 100 deep he begins, 95 deep he stands again.
- **Who lies**, because he was thrown down, is tired out or paralysed, goes after his body that rolls: `Ask::afterBody`, with the speed that brings him to the middle of
  it within this frame. It may be any speed, and he still goes only where he could have walked. The speed holds in the air too, and he keeps it when the game no longer says
  `afterBody` there: so ask it only as long as the body is worth following.
- **A blow from above**: only what goes sideways in a knock counts.
- **Set down** he is at that place to the unit, and at the first step after it he is let out of what he is inside of, if anything. So whatever stands
  there must be in the world by then. Where room is hard to find that takes some steps more; until then he stands still and does nothing that is asked. With a speed he is in the air: a saved game can go on in the middle of a fall. How long he had already fallen too fast
  is not known then, and does not count for damage.
- **The same to the last bit**: `Save` writes all that he is as bytes, and `Restore` gives it back to somebody of the same shape and rules. In a world that is as it was he
  then goes on as if nobody had saved: in the middle of a jump, or while he is looked a place for. With `bodies`, whose `Save` does the same for the world, a trial can go back to any step.
- **Water walking** is `Ask::onWater`, with the height of the water in `Ask::surface`. The game says it as long as he has it and there is water where he is, and then
  does not ask whether he swims. When it ends, it keeps giving `surface` until he swims or stands. His state is "water" in both, so `Outcome::swims` says whether the 97 of
  a swimmer count in his place.
- **Out of the water** he jumps with `Ask::jump` while his place is less than 35 under `Ask::surface`; `Outcome::mayJump` says so. While he rises,
  `Ask::swims` does not count.
- **What is long** may turn less far than asked, or later, when a wall is in the way: `Outcome::heading` says how it stands. Set it down with its heading.

## How it works

He is three shapes. A cylinder, narrower at the top, goes sideways and finds walls; it begins a step above his feet, so lower things do not stop
it. A cone on its tip goes down and finds the ground: on the edge of a step it touches sooner than its tip does, which lifts him before he is there. A
wide flat disc says whether something still carries him when the cone touches nothing.

What carries him he remembers as a point on that body, so it takes him along whichever way it goes. An animal that is broad for its feet narrows below, or it
could not stand on a slope; a long one is such a round at both ends with flat sides between them, and stands on two feet.

**A long animal turns where it has room**, and what it meets pushes it aside, at most 240 a second. In a narrow way it is too stiff for that: a horse of 220 long
would never come round a corner, nor out of a dead end. So it draws itself in, down to a round as broad as it is, turns, and stretches again once there is room and it gets on. The
player sees nothing of that, only that part of it goes through a wall for a moment. It does so in two cases only: when it stands well once it has turned, and when it comes nowhere
for a quarter of a second while the way bends or leads on beside it. Before a plain wall, or in a corner of a room, it keeps its nose out.

On stairs whose treads are less deep than he is wide, his body meets a step that is still one or two further on. When there is a tread before that step which
he can reach, and the stair is no steeper than 24 high and 12 deep, he is lifted over it.

On ground that is too steep he slides down and may not jump. Off the edge of something with such a top he slides faster, unless he pushes on towards it. Where something holds him there he may, but no higher than from the place where he last stood
well; and where that does not help, he goes back to that place, through what holds him. So nobody stays in a crevice, and nobody climbs a cliff from notch to notch.
When that place is in the crevice itself, because he slid in, it is one before it from which he went on for at least his radius.

Who goes after his body looks for ground, steps and walls after each 12 of his way, until something stops him; the rest of that frame he only leans against it. He does not go
back to where he last stood well: that goes through what holds him, and he does not go there by himself.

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

**Who swims** glides along what his cylinder meets, up and down too: of all the faces that he touches in a step he takes the way nearest to
his wish that goes into none of them, along one or along the edge between two. Steep ground under his cone lifts him on his own line, but no faster than he
goes. That ends with his place 5 under the surface: only a bottom that he can walk on lifts him further. So a steep rock does not take him out of the water,
and he goes round it there. A face that stands upright to him, or the broadest edge of a rock against his side, stops him when he meets it square. He
does not glide over somebody else.

**Who walks on water** has a floor 5 under its surface that only carries. He walks into it from the shore, a fall ends on it without harm, and he jumps from it as on land. Who is under it
comes up at 17 a second at every frame rate, also while he goes, and sinks as fast when it ends, until he swims or stands. Meanwhile he goes as asked. Where he looks does not count, so he
does not dive. A steep shore is a wall to him, and he goes along it.

**What is a front** counts only for who is inside or behind something. The order of the corners of a triangle says it, unless each triangle is there twice, once for each side: then every line goes
in and out at each face, and nothing has an inside. `World::fronts` tells it there, and it only chooses one of the two sides, so for the ground it may just be up. A triangle of which it says 0
is open from both sides: it holds nothing inside, and ends a line on which he looks for a way out. So a rock or a room of which the triangles have a front of 0, or that is a piece without
`fronts`, has no inside, as without `World::fronts`: who is set down in there and touches it goes to the nearest place with room, which may be within, and who touches nothing stays.

**What is an edge** he finds out himself. Where he meets a triangle in its middle, or on a seam of a flat floor, the direction out of it is that of the triangle; on a real edge it goes from
the edge to him. Jolt can tell these apart too, but only from the front of a triangle, and in a world of [bodies](../bodies) each triangle is there twice, once for each side: one of the
two says of every edge that it is hollow. He then met the edge of an upright band as a ceiling, and the edge of a table as a wall across his way. So the triangles about the
point are looked at, whichever way they face and however often they are there: a direction is possible when none of them rises above it. When none is, the triangle that is nearest to it counts.

Jolt's own classes for characters are not used. They hold a person up in another way at edges and on steps, and those are what the
limits are about.

## Sizes

A `Shape` as it comes is a person. `Shape::Of` makes that of an animal from half its breadth and its length:

| | From the game | `ahead` | `feet` | `tip` | `step` | `leans` |
|---|---|---|---|---|---|---|
| Mudcrab | 15.9, 84 | 28.0 | 7.3 | 2 | | yes |
| Boar | 16.5, 140 | 55.3 | 23.8 | 2 | | yes |
| Wolf | 16.5, 126 | 48.3 | 18.9 | 2 | 30 | yes |
| Rat | 20, 112 | 37.9 | 14.5 | 2 | 26 | yes |
| Bear | 21.4, 158 | 59.4 | 30.8 | 2 | | yes |
| Horse | 36, 220 | 75.8 | 61.7 | 3.3 | 28.7 | yes |
| Imp | 16 | 0 | 0 | 2 | 20 | no |
| Wisp | 20.4 | 0 | 0 | 2 | | no |
| Ghost | 30 | 0 | 0 | 2 | 40 | no |
| Wraith | 30 | 0 | 0 | 2 | | no |
| Ogre | 51.8 | 0 | 0 | 12 | 40 | no |

- `radius` is half the breadth.
- `step` is what was measured, and the game gives it if it wants it. Without it an animal takes the 28.7 of a person.
- How far apart the feet are was measured at the rat, the wolf and the horse, on slopes; the others follow a line through those.
- How high each is was not measured. All have the height of a person: see question 14 in [QUESTIONS.md](QUESTIONS.md).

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
- Every animal walks through ways of twice its breadth and 4, 20 and 60 more, with two bends of 22 to 135 degrees, turns round at a closed end and comes back; and through a
  door of twice its breadth and 4 more into a room, to all four corners, and out again. Of those 4,234 trips all arrive. The slowest loses 7 seconds. Another 122 are not counted: there it is told
  to turn before it is round the corner, and it has a wall before it. The test does every
  seventh of the trips along bends each time, and all of them with one constant.
- `tools/compare.py` walks 485 measured routes again, most at three rates, and compares them with today's game. The measurements are not in
  this repository.

What the comparison says now of 1217 tracks. "Same" means within the difference that today's game has with itself, and a little:

| | Tracks | Same | Differ | Reach something else |
|---|---|---|---|---|
| Flat, gaps, ceilings, walls, corners | 192 | 185 | 7 | 0 |
| Steps, stairs, slopes | 354 | 181 | 172 | 1 |
| Edges, holes, jumps, ledges, falls | 354 | 209 | 142 | 3 |
| Doors, knocks, persons, meetings | 90 | 60 | 30 | 0 |
| Animals on steps and slopes | 174 | 72 | 102 | 0 |
| Animals before walls and in narrow ways | 53 | 12 | 41 | 0 |

- Most stairs and steps differ because he does not hop at the top.
- The one stair that reaches something else is a run down seven high steps at 30 frames, where he is a tenth of a second late at the bottom.
- Ledges differ because he does not hop on top, and because today's runner may stay hanging on an edge that is just too high. Here he
  comes down again.
- A walker who comes to a hole of 48 hangs stuck between both edges in today's game. Here he climbs out ahead, at each of the
  three rates. Those are the three among the holes. A runner gets over it in both.
- Animals follow a person who is not in the scene, and the table counts it as a difference that their tracks end at that one. In front of a narrow way they push at its mouth
  until they are in, and when that happens differs each time.
- In a way that is only just wide enough the ogre, the rat, the boar, the mudcrab and the ghost need up to 11 more than in today's game. A bear gets through one 4
  narrower. Twice the breadth and 4 more is enough for all.
- Of 299 tracks through real places none reaches something else.
- Of the 26 tracks of water walking and of animals over deep water 5 are the same, and none reaches something else. On the water he goes level with today's, 3 to 5 higher. The others
  differ because he does not dip after a fall or dive when he looks down, comes up at an even 17 a second, or because the rat and the wolf swim another way.
- One step of a person takes 2.4 to 3 microseconds on an Apple M-series, the time for reading and writing the files included.

`tools/WanderMain.cpp` lets people wander at random through a scene: they walk, run, jump, turn round and get knocks, at even and uneven frames up
to a tenth of a second. It says when somebody goes through a surface, is more than 2 deep in something for half a second, or comes nowhere for a second while
no direction leads him away.

| | Walks | Through a surface | More than 2 deep | Stuck |
|---|---|---|---|---|
| Persons in seven real places | 7,000 | 0 | 5 | 0 |
| Each of the 11 animals in the same places | 15,400 | 0 | 1 | 6 |
| Persons in 187 made-up places | 18,600 | 0 | 1 | 0 |
| Wolf, bear, rat, horse and ogre in those | 18,560 | 0 | 2 | 0 |

- Animals do not jump here, a horse excepted, and so they stay in a hollow that is deeper than their step. Of ten that got stuck, nine had come down into one from 31 to 87 above it. The tenth, a ghost,
  60 broad, stood in a niche of 60.1. The code from before the animals had their own sizes does the same with somebody that broad: 12 in 7,000 walks, and now 11.
- Those that are too deep lie pinched between two walls or rocks. Two of them were looked at and were 2 to 3 deep. Those
  in the made-up places are on their way back out of a crevice.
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

At a lake 800 persons and 160 ghosts wandered so with water walking, half of them with it going on and off at random. Nobody went through a surface or got stuck, no feet came above 5
under the water, and no fall on it hurt. From sinking to swimming the feet go 2 down in one frame; no other leap was seen.

Two more trials were done with others, at 30, 60, 144 and uneven frames:

| | Before | Now |
|---|---|---|
| 6,912 falls on somebody beside a wall: hung over the floor for more than half a second | 356, up to 4.2 s | 0, at most 0.33 s |
| 240 fights of 25 s in a closed room with one to six others: the same | 138, up to 2.3 s | 0, at most 0.42 s |
| The furthest he went aside in a 30th of a second in those fights | 58.7 | 14.1 |
| A step in those fights | 0.011 ms, 0.46 at most | 0.007 ms, 0.51 at most |

These times were taken while the machine did other work. Out of a rock of some 30 triangles it takes 0.3 ms.

