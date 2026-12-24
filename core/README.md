# Core

Points, matrices, turns, placements, colours, balls and planes: the mathematics under everything in the game. And the lists that
hold everything: array, set and list. Plain data, no dependencies, no global state. The headers can be read by C++14, and everything
short is inline.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the mathematics must do.
- [LISTS.md](LISTS.md): what the lists must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

## Use

```cpp
#include "septim/core/Shapes.h" // Or one of the others: Numbers, Points, Matrix, Turn, Placement, Colour.

using namespace septim::core;

const Placement hand{FromAnglesXYZ(0, 0, angle), {10, 20, 30}, 1};
const Placement sword = hand * inHand;    // `inHand` hangs under `hand`.
const Point3 tip = sword * Point3{0, 0, 90};

Point3 way = tip - eye;
const float distance = Normalize(way);    // 0, and zeros, when there is no direction.
```

- **A positive angle turns the way of the game** in `Matrix.h`, and the way of the books in `Turn.h`. The names say which file
  you are in, not which way it goes: read the top of both.
- **A new point or matrix holds anything.** A new colour, plane or placement with missing parts does not.
- **`Between` does not choose the short way.** Change the sign of one turn first when `Dot` is below 0.

## The same bits

Many functions must give the same bits as the present program, on ARM and on x86_64. That depends on the order of a sum, and on
ARM also on what stands in one expression. So:

- Build it like the game: `-O2`, no fast mathematics, no flag about contraction.
- After a change to `Points.h`, `Matrix.h`, `Turn.h`, `Placement.h` or `Shapes.cpp`, run `core_compare FOLDER` on both processors. The
  test "bits" fails when something changed, but it cannot say which bits are right.

## Checked

- 11,705 measured cases on ARM and on x86_64 (run by Rosetta), with Apple's Clang: every function that must give the same bits
  does so in every case, and the others stay within their limits. Not counted are the cases that the description leaves
  out, and three with numbers so large that the present cross product goes beyond the largest float.
- The meaning of every function, on numbers of our own, in the tests.
- The speed, by the describing side: as fast as the present functions or much faster, but for the direction of a cross product
  and the matrix from an angle and an axis. Since then the first takes 0.8 of its time on ARM and 0.3 on x86_64, and the
  second 0.4 on both; not held against the present functions again.
- Not checked: GCC on ARM, and the sine and cosine of Windows and Linux.

`core_compare FOLDER [FUNCTION]` shows for each function how far it is off, and for one function each case that is wrong.

## Lists

```cpp
#include "septim/core/Array.h"
#include "septim/core/List.h"
#include "septim/core/Set.h"

Array<Light*> lights(8, 4);                       // Room for 8, and 4 more than needed when it is full.
const std::uint32_t place = lights.AddFirstEmpty(sun); // This number stays right: what is taken out leaves a hole.
for (std::uint32_t i = 0; i < lights.Size(); ++i)
    if (lights[i] != nullptr)
        Shine(*lights[i]);

List<Actor*> actors;
const List<Actor*>::Position rat = actors.AddEnd(aRat); // Good until this item goes.
for (auto p = actors.Front(); p != nullptr;)
    p = IsDead(p->value) ? actors.RemovePosition(p) : p->Next();
```

- **Array:** places that may be empty. **Set:** values one after another, where the last one fills the gap. **List:** positions that
  stay good.
- `SetAt` does not check the room; `SetAtGrow` makes it.
- What goes out is let go at once, and after it is out: an object that looks at the list while it ends finds it right.
- An array and a set can be copied. A list can only be moved, because positions point into it.
- **Memory:** each list has its own, in pieces that grow. So two lists never wait for each other. A list that is cleared keeps at
  most 4 KB.

**Checked**

- All 3,880 steps in 98 cases of the describing side, with `lists_compare FOLDER`: the same answers and the same contents.
- Counting pointers, objects that use the list again while they go, 200,000 items, values out of the list itself, many random
  actions against a plain model, and threads with lists of their own, in the tests. Also with the checks for memory, undefined
  behaviour and threads.
- The time, with `lists_time`, on an Apple M5 Pro with other work running, for pointers:

| | 10 items | 1,000 | 100,000 |
|---|---|---|---|
| Array: add, take out | 4.4 and 0.4 ns | 1.7 and 0.3 ns | 1.8 and 0.3 ns |
| Set: add, take out | 3.5 and 0.4 ns | 0.4 and 0.3 ns | 0.5 and 0.2 ns |
| List: add, take out | 2.0 and 1.3 ns | 1.6 and 2.1 ns | 1.6 and 1.7 ns |

  Memory for a new list is in the time for adding. Finding looks at one item after another: 0.1 ns for each in an array or a set, 0.3
  in a list. The present lists were timed by another program: 1.7 ns for adding to an array, and 4.3 ns for adding at the end of a
  list and taking out at the front, which takes 0.6 ns here.
- Not checked: in the game, and with the memory of the game.
