# Scene

The tree that the game world hangs in: things under things, each with a place and a ball. It uses [core](../core) and nothing else, and has
no global state. The headers can be read by C++14.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do, and how it is made.
- [QUESTIONS.md](QUESTIONS.md): what is open.

**Built:** places, balls, children, names, finding, bent shapes, copies and sight. Looks and lights are to come.

## Use

```cpp
#include "septim/scene/Thing.h"

using namespace septim::scene;

const Held<Thing> house = Thing::Make();
const Held<Thing> door = Thing::Make();
door->SetPlace({turn, {40, 0, 0}, 1});
door->SetBall(ballOfItsCorners);
house->Hang(door);                   // Gives the number, 0.
Update(*house, {time});              // On any thread, as long as the house hangs nowhere.

world->Hang(house);                  // Only on the thread that the world belongs to.
Update(*world, {time});              // Works out what changed, and nothing else.
door->WorldPlace();                  // As the last pass left it.

struct Swings final : Mover
{
    bool Move(Thing& thing, const Pass& pass) noexcept override
    {
        thing.SetPlace(PlaceAt(pass.time));
        return pass.time < end;      // False: no more turns until somebody calls Wake.
    }
    Held<Mover> Copy() const override { return Held<Mover>(new Swings(*this)); }
};
door->Add(Held<Mover>(new Swings));

Thing* hand = FindByName(*world, "Bip01 R Hand"); // Find.h. The first one in the order of the walk.

const Held<Thing> another = Copy(*house); // Copy.h. On any thread, as long as nobody changes the house.

SightList list;                      // Sight.h. Keep it, and Clear it for each view.
See(*world, {camera, PlanesOf(view, camera.turn, camera.move), lastPass}, list);
for (const Seen& shape : list.shapes) // Plain numbers. Another thread may draw them while the world goes on.
    Draw(*shape.drawn, shape.place, shape.solid);
```

- **A mover that stopped needs `Wake`** to go on. It is the one thing that a caller can forget.
- **A mover that points at a thing** keeps a `Link`, and points it inside the copy in `Follow`.
- **`ReplaceWorldPlace`** holds until the next pass, so a mover that replaces a place does so in every pass, in `Placed`. For a body
  of the physics there is `FollowBody`.
- **Nothing in a pass asks for memory**, but a mover that hangs something does.

## Checked

- Checks 1, 2, 3, 5 and 6 of the describing side, and the rules of BEHAVIOUR.md, in the tests. Also random changes against a plain way that works
  out everything, a chain of 200,000 things, branches built on four threads, and 300 branches
  that one thread builds and hands over while the other passes over the world.
- The same tests with GCC 15 on Linux, with the checkers for memory, undefined behaviour and threads: nothing found.
- The tests themselves: ten faults were put in on purpose, such as a hidden child that does not count, or work that is forgotten in a branch
  that is left out. Each is noticed.
- The time, with `scene_time`, on Windows with much other work running, the quickest of 100 passes. The world has 100 groups of 100 models of
  10 things, so 100,000 things:

| Models that move, spread over the groups | Microseconds |
|---|---:|
| 0 | under 0.01 |
| 1 | 5 |
| 100 | 910 |
| 1,000 | 2,700 |
| 10,000, so everything | 18,100 |

- With one model that moves in each group, most of the time probably goes to the balls of its 99 neighbours, which are joined again; that
  was not measured apart. They could stand
  beside each other in the parent. That waits for the numbers of the game.
- Not checked: in the game, against a recorded tree, with Clang, and on ARM.
