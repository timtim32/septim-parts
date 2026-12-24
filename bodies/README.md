# Bodies

Loose things that fall, slide and roll through the world, on [Jolt Physics](https://github.com/jrouwe/JoltPhysics).

- [BEHAVIOUR.md](BEHAVIOUR.md): what it must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

Built so far: the world with loose bodies. Pushing, holding, triggers and hits come next, then joints and the dead, then saves.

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
  `JPH::JobSystem`; the outcome is the same to the last bit.
- **Lengths are game units.** `Settings::unit` says how long one is in metres, and shapes must be made with the same one.
- **The walking part works in the same world**: `World::Physics()` gives it what it asks for.
- **`Step` says no** when `Settings` left too little room. Then some things did not see each other.
- An id is not given out again until its place was used 255 times more.

## How it works

- **Two half steps** of Jolt in each step, and every loose body looks ahead along its way. Without both, thin floors do not hold what falls fast.
- **A guard against falling through**: Jolt does not look ahead along the turning of a body, so the end of a long thing that spins fast could come out below a floor.
  When the core of a body passed a still surface in a step, the body goes back to where it was, without its speed towards that surface. When it sticks there, it is
  lifted out.
- **Triangles are kept twice**, once for each side, because Jolt stops things at the front of a triangle only. First neighbours are made to face the same way,
  or things would catch on the seams of a flat floor.
- **The rounding** goes around a hull by moving each of its faces out.
- **Falling asleep**: Jolt has one time for everything; here each body has its own. The part looks itself how long each body stayed in its place, and
  Jolt only sees to it that what touches falls asleep together.

## Build

See [common/jolt](../common/jolt/CMakeLists.txt): without `SEPTIM_JOLT`, `SEPTIM_FETCH_JOLT` or a target `Jolt` the part is left out. It is made for commit
`cf702b3f421e90f82c8310b0d1691bbc30db87b5`.
