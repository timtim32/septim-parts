# Geometry

Turns the separate lists of a mesh (places, normals, colours and so on) into the rows of bytes that a graphics card wants,
says what to make again and what to draw, and hands out pieces of shared buffers. It has no dependencies, never talks to a
graphics card, keeps no global state and starts no threads.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

## Use

```cpp
#include "septim/geometry/Pieces.h"
#include "septim/geometry/Rows.h"

using namespace septim::geometry;

Mesh mesh; // Points at the lists of the caller.
mesh.vertices = mesh.inUse = 4;
mesh.place = {places.data(), places.size(), 3};
mesh.triangles = {numbers.data(), numbers.size(), true};

const Layout layout = hasShader ? LayoutOf(GameLayout::Common) : LayoutWithout(mesh);
const ToMake make = WhatToMake(made, mesh, nullptr, layout, Changes::NowAndThen, COLOURS);
if (make.anew)
{
    rows = shared.Take(RowCount(mesh), id); // One Pieces for each size of a row.
    ...
}
RowsWanted wanted;
wanted.groups = make.groups;
std::string error;
if (!WriteRows(mesh, nullptr, layout, wanted, memory, size, error))
    Log(error); // "a triangle with a vertex that does not exist"

const Draw draw = WhatToDraw(mesh, nullptr, rows->first, numbersOfTriangles->first);
```

- **A body part** goes along as the second argument, with the lists of the whole body in `mesh`.
- **Triangle numbers** are used as they are: copy them, unless `groups` has no `TRIANGLES`.
- **Rain** has rows in two buffers, so two layouts: `Rain` and `RainExtra`.
- **A second shader:** `layout.Serves(second)` says whether the same rows will do.
- **A piece that is given back** is free only after `Done` with its moment, for example the number of the last frame that
  the card has finished.
- **Threads:** everything in `Rows.h` and `Layout.h` can run on any number of threads at once. `Pieces` is for one at a
  time.

## Design

- **A layout is data**, not a piece of code for each shader. A mesh without a layout gets one made up from its lists, and
  then goes the same way as all others.
- **All checks come before the first byte.** So a damaged mesh leaves the memory as it was.
- **Memory of the card** may be slow to read: each byte is written once, in rising order, and never read.
- **Hand-outs** take the smallest free piece that fits, and free neighbours join at once.
- **Smaller rows** (`Layout::Smaller`) are there to try: 72 bytes become 36. The shaders must know about it, and the
  picture changes in the last bits, so nothing uses them by itself.

## How close it is

- The 16 cases of the describing side come out byte for byte, and its table of layouts is held against the code.
- Random meshes with every layout, whole, in ranges and by groups, are compared with a second, plainer way of working it out.
- A million random hand-outs and returns: no overlap, and at most 14% was lost in holes when a new buffer was needed.
- Speed on one core of an Apple M5 Pro, checks included: 5 to 7 GB of rows per second. Memory of the card is slower.
- Every mesh and body part of the game's files that the game accepts, 40,605 and 2,365: none refused, and in 16.9 million
  rows no place, normal, colour or place in the picture was wrong. With their sizes at most 3% was lost in holes.
- 24 mistakes were planted in the code one at a time, and the tests caught them all.
