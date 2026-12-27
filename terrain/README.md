# Terrain

Answers for a point of the ground outdoors: in which cell it lies, how high and how steep the ground is there, of what kind,
and whether there is water over it. And which cells live around somebody who walks.

Plain numbers in, plain numbers out: it knows no files, no picture and no physics, and uses no other part.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

## Use

```cpp
#include "septim/terrain/Around.h"
#include "septim/terrain/Terrain.h"

using namespace septim::terrain;

Cell cell;
cell.heights = heights;                                   // 33 by 33. Empty: there is none.
cell.water = 0;
cell.quarters[0].lowest = {pictureNumber, material, myNumber};
cell.quarters[0].layers.push_back({kind, shares});        // 17 by 17.
Prepare(cell);                                            // Puts together what looks the same.

const auto spot = SpotOf(x, y);                           // Which cell, and where in it.
const Ground ground = At(cell, *spot);                    // height, slope, up, kind
const auto water = WaterOf(cell);                         // Its height, or nothing.

middle = MiddleAt(middle, x, y);                          // The middle of the 5 by 5 cells that live.
for (const CellPlace& next : Coming(middle, x, y))
    Fetch(next);
```

- **A cell that is not in memory has no answer.** Who asks looks for the cell himself, so he knows. Do not take -2048 for
  the ground then.
- **`Triangles`** gives the corners of the flat triangles for a mesh, for a whole cell or a quarter. Give it
  `IN_THE_PICTURE` or `UNDER_THE_FEET`: these two and `FOR_ANSWERS` are the one place where it is decided how a square is
  cut.
- The kinds come from what was put together, and so do the layers that one draws: at most 8 over the lowest.

## Tried on the game's files

`terrain_files` in [tools/files](../tools/files): the 28 points in the game of which the page of the describing side says the
answer are right. Over all 33,550 cells outdoors 15,509 have water; 129 borders of 58,011 do not fit, 12 of them in Tamriel;
and the two ways to cut lie as far apart as that page says. `[file]`
