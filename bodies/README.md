# Bodies

Loose things that fall, slide and roll through the world, on [Jolt Physics](https://github.com/jrouwe/JoltPhysics).

- [BEHAVIOUR.md](BEHAVIOUR.md): what it must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

Built so far: the world with loose bodies, what the game does to them, arrows, what may meet and what the game is told of it, joints and the dead, and saves.

## Use

```cpp
#include "septim/bodies/World.h"

using namespace septim::bodies;

World world;

Piece box;
box.half = {9, 12.7f, 2};
box.rounding = 0.7f;                               // Outside the size, as in the files.
Body book;
book.shape = Shape::Make({box}, Shape::For::Loose); // Once for each model; share it.
book.weight = 1.3f;
book.place.at = {x, y, z};
const BodyId id = world.Add(book);                 // Asleep, until something wakes it.

while (time >= STEP)
{
    world.Step();
    time -= STEP;
    for (const State& state : world.Moved()) {}    // Place, speed, spin, awake or asleep.
}
const Place place = world.Between(id, time / STEP); // For the picture.
```

- **One thread changes a world or lets it step.** Between steps any number of threads may read. A step can be spread over threads that the caller gives, as a
  `JPH::JobSystem`; the outcome is the same to the last bit. They are used from 32 loose things awake on, because with less to do waking them takes longer than they save.
- **Lengths are game units.** `Settings::unit` says how long one is in metres, and shapes must be made with the same one.
- **The walking part works in the same world**: `World::Physics()` gives it what it asks for.
- **`Step` says no** when `Settings` left too little room. Then some things did not see each other.
- An id is not given out again until its place was used 255 times more.

```cpp
struct Rules : Meetings                             // What meets. Asked often, and from more threads at once.
{
    bool MayMeet(const Named& one, const Named& other) const override { return table[one.layer][other.layer]; }
};

world.Push(id, {0, 300, 0}, point);                 // A blow.
world.Hold(id, grip, hand);                         // In the hand; MoveHold in each step, then LetGo.
world.Hold(id, Grip::Far(), place);                 // By telekinesis; to throw it LetGo, then SetSpeed.
for (const Touch& touch : world.Touches())          // After each step.
    if (touch.begins && !touch.zone)
        PlaySound(touch.one.material, touch.other.material, touch.speed, touch.point);
```

```cpp
Joint knee;
knee.kind = Joint::Kind::Hinge;
knee.one = calf;
knee.other = thigh;
knee.its = {{0, 0, 0}, {0, 1, 0}, {1, 0, 0}};       // In the calf: where, the axis, and the direction whose angle counts;
knee.others = {{30, 0, 0}, {0, 1, 0}, {1, 0, 0}};   // the same in the thigh.
knee.low = 0;
knee.high = 2.09f;
world.AddJoint(knee);
```

- **A save** keeps what `Read` tells of each body, and `Load` takes it back. How hard joints and touches pulled is not kept, so what was falling goes on nearly, but not to the last bit, as it
  would have.
- **The same to the last bit**: `Save` writes the whole world as bytes, with how hard joints and touches pulled, who touches whom, and what is held; `Restore` gives it back.
  The world must have the same bodies and joints then, made in the same order. So it serves to go back in a trial, or for a save of the same place in the same build of the
  program. What differs is refused before anything changes; then `Load` is there for each body.
- **Somebody dies**: his limbs are `Driven` along the animation, and `SetMotion(limb, Motion::Loose)` lets each go with the speed it had. Give the limbs of the dead
  `rounds = 4`, `rest.seconds = 0.5` and `rest.way = 3`: they stir a little for long. In the hand every limb is pulled equally hard,
  whatever it weighs: `Grip::most = 225000 / weight`.
- **An arrow in flight** is a question: each frame `Sweep` a ball of 0.7 from where it was to where it is. At a hit `RayOn` tells where it goes into that one body; in somebody `Ray`
  with a `Choice` of his limbs tells which one, or else `Nearest`. Then its body, which is `Driven`, is `Put` there, and `Stick` lets it go along with what it hit.
  When it bounces, `SetMotion(arrow, Motion::Loose)` and `SetSpeed`.
- **What sticks in something** is in its place there after each step, and in `Moved` when the other is; for the picture `Between` keeps it there too. It does not push what it is in,
  nor what hangs together with that by joints: with an arrow in his trunk that stopped his own arm, somebody dead never came to rest. Whether it stops other things, `Meetings` says.
- **An arrow in a thing that hangs**: `SetMiddle` puts the middle of the weight of that thing elsewhere, and later back to what `Middle` told before.
- **A person or animal** is one `Driven` body. After each step of the walking part, `Put` him at his new place: rays find him there at once, zones and traps after the next step, also
  after minutes of standing still. His limbs follow the animation with `Drive`. `Meetings` says that he and loose things do not meet; then he wakes none either.
- **Somebody sits down or gets up**: `SetShape` gives the same body another shape. No zone or trap is left as long as he still reaches it.
- **The walking part searches for itself** in `World::Physics()`. In its filter it asks `WhoIs(body)` for who that is and whether it is a zone, and at a hit `WhoIs(body, piece)` for
  the piece and its material too. For its `World::fronts` it asks `FrontOf(body, piece)`, which gives the direction in `Piece::fronts` as the body stands now, and 0 where there is none.
  None of these takes a lock.
- **A zone** tells of everybody that `Meetings` lets it meet and that can move: awake, asleep or standing still, from its first step on. Who is in it is looked for after
  each step, so what passes right through within one step is not told. Who is in stays in until he is 0.1 unit away from it. A zone of triangles sees only who touches the triangles;
  make its shape `For::Loose` to have what is between them too. It does not see other shapes of triangles.
- A ray finds a zone only when `Choice::SeesZone` says yes; `Found::zone` says that it is one.
- **A ray** (`Ray`, `RayThrough`) meets a triangle only when it runs against the direction in `Piece::fronts`; the land's is up. Everything else, moved
  shapes too, is stopped from both sides. It does not meet a solid piece that it begins in.
- **A moved shape** (`Sweep`, `SweepThrough`) that touches something at its start is stopped by it only when it goes further in, by more than a hundredth of a
  unit or a two thousandth of its way.
  When it seems to slide along a solid piece or to leave it, the part looks further along its way whether it goes in after all: near a thin edge Jolt can be
  wrong in that. A sweep that grazes nothing pays nothing for it. For the ball of an arrow at 60 frames a second (`bodies_cost "a sweep"`, Apple M5 Pro): 0.04
  millionths of a second past everything, 0.4 into a sheet, both as without the look, and 1.6 instead of 0.4 when it slides exactly along a sheet.
- **After adding many bodies**, rays are slow until the next step: 25 millionths of a second in a place of 2,500 bodies, and 0.4 to 0.5 after it. Jolt sorts them in a step.
- Other parts may put bodies of their own into the world. They stop these and are stopped, but nothing is told of them and no ray finds them.

## How it works

- **Two half steps** of Jolt in each step, and every loose body looks ahead along its way. Without both, thin floors do not hold what falls fast.
- **A guard against falling through**: Jolt does not look ahead along the turning of a body, so the end of a long thing that spins fast could come out below a floor.
  When the core of a body passed a still surface in a step, the body goes back to where it was, without its speed towards that surface. When it sticks there, it is
  lifted out. Only what went further than the largest ball in it leaves room for is looked at, which in a fight is one body in thirty: how deep each body was in what stands still is known
  from its touches.
- **Triangles are kept twice** in one mesh, once for each side, because Jolt stops things at the front of a triangle only. First neighbours are made to face the same way,
  or things would catch on the seams of a flat floor.
- **Seams between the pieces of a floor** ([Seams.cpp](src/Seams.cpp)). Jolt looks at a thing with one body at a time, so the edge of the next box pushed back what came rolling over a level floor, and
  threw a roll up to 99 units high. Now a touch does not count when the piece that is touched lies wholly under the plane on which the thing already lies: what lies on a plane is above it everywhere, so
  that piece cannot be in its way. What stands out by more than 0.1 is a real edge. When each of two pieces is under the plane of the other, as on a ridge, both hold. Only what runs into a piece at more than one unit a second by going along
  is looked at, and not what comes down on a level top, so what lies still costs nothing. A floor of boxes gives the same way as one of one piece, to the last digit for the roll. Not covered: a floor that bends upwards at a seam, where the next piece does rise over the plane.
- **A push into the floor** ([Blows.cpp](src/Blows.cpp)). Whoever walks into a thing also pushes it down. Jolt let the floor brake that in the same step: a roll lost a quarter of its speed at once, stayed behind, and was pushed a second time.
  Now the floor holds the thing up in that step and brakes it at the start of the next one, as hard as friction can after what the floor had to hold. It counts as a push when the game gave a thing more than 20 units a second into what stands still and it
  touches that. What fell there by itself, limbs, and what is held or in water are braked as before.
- **A bounce** ([Bounces.cpp](src/Bounces.cpp)) comes out as with whole steps. A step has two parts here, and what landed in the first one lost some of its speed to the gravity of the second, and to Jolt, which
  bounces without the gravity of the part itself. So a ball came up with 0.23 to 0.29 of its speed instead of 0.30, by when in a step it landed. Now the bounce for Jolt is worked out so that the speed after the step
  is the root of the two bounces times the speed that a whole step of gravity gives. Only what lands on something that stands still, and not what the game pushed in the same step.
- **The rounding** goes around a hull by moving each of its faces out, and so it does with a box that is thinner than its rounding: with square corners one arrow in nine stayed on its narrow edge. Triangles get theirs when something touches them ([Rounding.h](src/Rounding.h)), because those of
  Jolt have none. It is meant for something small, as the 0.7 of the files. `Ray` and `Sweep` find the triangle itself, without it.
- **The hand** is a spring that is worked out from where it will be after the step, so that it never swings up, whatever its strength. A held thing loses
  a quarter of its speed in each step, which gives it its top speed; its spin is left alone.
- **Limbs and hinges** are this part's own ([Turning.h](src/Turning.h)), because the limits of Jolt are hard and the same to both sides. Here each limit is a spring that just does not swing,
  with a most that it can do. More than 0.3 radian past the limit that most grows, up to what the spring asks: with a fixed one the trunk of a falling deer folded the neck over
  in nearly every death, now and then past 180 degrees, where the spring pushed it on and round, and the head went up and down without end. No limit turns two limbs
  back faster than 7 radians a second, so what comes from far does not throw what hangs on it. The point and the axis are held by the sums of Jolt, in the same joint: while people fall dead the solver spends more time on joints than on anything else but
  triangles. How heavy two limbs are for each other is worked out once in each half step, and again only when they turned more than 0.05 radian in it.
- **What hangs on a joint with limits** resists turning about each axis with at least a fiftieth of what it does about its heaviest. A sword at the hip does so 500 times less about
  its length than across it. It spun at its top speed while its owner lay dead, and shook them for up to 3 seconds. When it comes loose it is itself again.
- **Touches** are kept by pair of bodies, not by piece. Jolt also tells of what is only near; that counts when the two would meet within the half step.
- **What does nothing costs nothing**: with nothing awake a step goes once past the search tree and is done. Whoever is put where he already is may go on sleeping.
- **What is driven** has a search tree of its own, so that somebody who walks leaves alone the tree of the loose things, which mostly sleep. It does not look
  for what stands still, because the two have nothing to tell each other.
- **Zones** remember who is near them. After a step only who moved or was changed is measured again; of the others only `Meetings` is asked. So a zone in
  which nothing happens costs next to nothing.
- **What starts deep in each other** goes apart by about 0.6 units in a step ([Inside.h](src/Inside.h), `EASES_FROM`). Jolt would take a fifth of the depth at once, again and again, and
  the stones of a bridge jumped 6 units when they were let go.
- **Falling asleep**: Jolt has one time for everything; here each body has its own. The part looks itself how long each body stayed in its place, or crept
  so slowly that nobody sees it, and Jolt only sees to it that what touches falls asleep together.
- **Touches are used again only while two bodies hardly moved**, 0.02 millimetre: of something that rolls the old point lies behind its middle and
  pushes it on. With the millimetre of Jolt everything round ended up rolling at 8 units a second for ever.
- **Everything has a skin on its inside**, 0.2 units, also what has no rounding in the files. While two things are less deep in each other than their skins,
  Jolt knows the way out for sure. Without it two flat faces that just touched were now and then pushed 8 units sideways in one step.
- **The solver goes round more often for a high pile**: 10 times for what lies on the ground, 20 more for each loose thing under it, and 50 at most. All that touches goes along with the
  highest. What puts joints back goes round 4 times. Of 90 stacks of ten things, each with tiny differences at the start and let down from 0.3, boxes and hulls go 0.20 units aside at
  most and cylinders 0.48. Let down from 1 unit it is 0.59, 0.47 and 0.66. From 2 units boxes and hulls go up to 0.91 aside, and some
  stacks of cylinders fall; with 50 rounds for all more of them did. Whoever gives a body its own `rounds` decides for it.
- **Slow things are braked**, as in the game: what is slower than 5.2 units and one radian a second loses 12% of both in each step, unless it is held or
  in water. Without it a roll that hangs on an arrow for a moment rolls off again.
- **Touches are seen ahead as far as a thing turns.** Jolt looks along the way of its middle, but the point of a
  sword that turns comes down much faster, and went up to 1.8 units into the floor. Jolt also starts to look ahead at a
  lower speed than by itself, for the end that swings down when the other end has hit.

## Build

See [common/jolt](../common/jolt/CMakeLists.txt): without `SEPTIM_JOLT`, `SEPTIM_FETCH_JOLT` or a target `Jolt` the part is left out. It is made for commit
`cf702b3f421e90f82c8310b0d1691bbc30db87b5`.
