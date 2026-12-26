# Core: how bones carry the corners of a body

Written by the builder in own words, after the page of the describing side of 26 December 2026. Where the two differ, that page counts.

Marks: `[code]` found in the present program by the describing side, `[file]` counted in the models of the game, `[counted]` in recorded
pictures, both by the describing side, `[own]` our choice.

## In short

People, animals and what they wear are meshes of which each corner goes along with up to four bones. Two functions, in `Bones.h`:

- **`RowsOfBones`**: from how each bone stands to the 48 bytes that the shaders read. For each body that is drawn, once a picture.
- **`CarryCorners`**: the same sum as in `common/shaders/bones.glsl`, on the processor, for the few corners that the game asks for itself.

They remember nothing, ask for no memory, and any number of threads can use them. `[own]`

## Bones for the card

A corner goes through the fixed placement of the bone, which takes it from the space of the mesh to that of the bone and never changes, then
through how the bone stands in the world, and then into the asked space. `[code]` The outcome is three rows of four numbers for each bone of the piece, in
the order of the list of the piece: how much of the x, y and z of the corner counts, and what is added.

- **The size** is the same in all directions, but not always 1: 0.8 to 1.1 were recorded, as people differ in height. `[counted]`
- **The origin goes off first.** At 100,000 units a float has steps of 1/128. The move of the bone and that of the asked space are both large and near each
  other, so between them nothing is lost. In the game the origin goes off last, and all that is small is rounded to those steps. `[code]` `[own]`
- **One origin for a picture.** The game makes the bones again for each step: the picture, a mirror in water, a shadow map. With one origin for all steps
  one set of rows does. `things` and `shadows` count on that. `[code]` `[own]`
- **Bones that two pieces share** are worked out twice. Most bodies have one piece: 2,441 pieces in 1,959 meshes. `[file]`

## Corners on the processor

Where a stain of blood falls on a body: all corners, once for each hit. And where particles are born on a mesh: two or three corners for each. `[code]`

- **Three weights count, and the fourth is what they leave of 1,** also when that falls a hair below 0. A fourth in the list is not read, so the
  processor and the card say the same. `[code]` `[own]`
- **A place** is the weighted middle of where its bones put it.
- **A facing** goes by the same rows, but is not moved, and is made 1 long at the end. So a larger bone counts for more, as on the card. One that is
  not longer than 0.000001 by then becomes 0, 0, 0, and the caller must expect that. `[own]`
- **The space** is the one that the rows were made for. For blood that is the space of the body, which has a turn and a size too. `[code]`
- **Which corners:** a list, or all of the piece. The places and facings are those of the whole mesh, and the piece says which are its own. `[file]`
- **Not for drawing:** every body in the game comes in pieces that the card can bend. `[file]`

## What is refused

Then the function gives a text that says what is wrong, nothing is written, and the caller leaves the body out for this picture. `[own]`

- More than 18 bones in a piece, as `PutBones` in `common` does, or more than 65,535 corners. The files have at most 18. `[file]`
- A bone or a corner that is not there. **A bone number past the end is good when its own weight is 0,** also when that is the fourth.
- Fewer fixed placements than bones, a list that is missing, no room for the answer.
- A number that is endless or none, in a placement, a weight, a place or a facing, or numbers so large that the outcome is. Only what is used is looked at: a
  bone that the piece does not have may hold anything.
- An asked space of size 0, or so small that its way back is endless.

A bone of size 0 is good: its corners come together in one point. No bones or no corners is good too, and gives nothing. `[own]`

## Cases

`core/tests/TestBones.cpp` has the 17 cases of the describing side by their numbers. Some of them, with "turned 90" for a quarter around z that takes x to y:

| Bone in the world | Fixed placement | Asked space | The three rows |
|---|---|---|---|
| Turned 90, move (10, 20, 30) | move (1, 2, 3) | the world | (0, -1, 0, 8) (1, 0, 0, 21) (0, 0, 1, 33) |
| Move (100010.25, -49980.5, 8030.125) | move (1, 2, 3) | move (100000, -50000, 8000) | (1, 0, 0, 11.25) (0, 1, 0, 21.5) (0, 0, 1, 33.125), exactly |
| Turned 90, move (10, 24, 30), size 2 | none | turned 90, move (10, 20, 30), size 2 | (1, 0, 0, 2) (0, 1, 0, 0) (0, 0, 1, 0) |

| Bones | Weights | Goes in | Comes out |
|---|---|---|---|
| One as it is, one turned 90 with move (0, 0, 10) | 0.5, 0.5, 0 | place (2, 0, 0) | (1, 1, 5) |
| Four, at x = 0, 10, 20 and 30 | 0.5, 0.3, 0.15 | place (1, 1, 1) | (8.5, 1, 1) |
| One as it is, one turned 90 with size 3 | 0.5, 0.5, 0 | facing (1, 0, 0) | (0.316228, 0.948683, 0) |

## How fast

At most 20 ns for a bone, so 0.05 ms for the 2,500 that a frame may ask, and at most 30 ns for a corner with its facing. How many bones a frame really asks was
not counted. `[own]`
