# Core

Points, matrices, turns, placements, colours, balls and planes: the mathematics under everything in the game. Plain data in floats,
no dependencies, no global state. The headers can be read by C++14, and everything short is inline.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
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
