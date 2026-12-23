# Geometry: what the part must do

**Ready for a builder since 2026-12-23, confirmed in the game.** Not published. First step of the renderer. Working name of the part: `geometry`.

For whoever builds it. This page describes behaviour only. Do not read Septim's or viblivion's source.

Source tags: `[code]` found in the game's own code by the describing side and written down as behaviour, `[file]` counted
in the game's 9612 models, `[measured]` compared with the present program in the running game, `[own]` our own choice.

**Confirmed `[measured]`:** 21.5 million values of 17,659 meshes, 764 body parts and 45,322 meshes without a layout, in
four places, against rules 1, 2, 4, 5, 6, 8 and 13. Not one was different.

## In short

The game keeps a mesh as separate lists: places, normals, colours, places in the picture. The graphics card wants one row
of bytes per vertex. This part turns the first into the second, says which rows must be made again when something
changed, and says what to draw. It never talks to a graphics card, keeps no global state and starts no threads. `[own]`

Bytes in, bytes out: that makes it easy to test, and the old and the new can be compared to the last byte.

## What belongs to this part

| Yes | No |
|---|---|
| The order and size of the values in a vertex | Shaders, pictures, colours of light |
| Turning lists into rows, and only what changed | Making buffers on the card and copying to them: Septim does that |
| Vertices of a body part from the whole body's lists | Moving bones, and bending a mesh on the processor |
| The numbers of the triangles, and what one draw covers | The order of drawing |
| Where meshes lie in shared buffers | When the card is ready with a piece of a buffer: Septim says so |

## The input

**A mesh.** Lists the caller owns; the part reads them during the call and keeps nothing. `[own]`

- The number of vertices, and how many of them are in use now (particles and text use fewer than there are). `[code]`
- Lists that may each be missing: place (3 numbers), normal (3), tangent (3), second tangent (3), colour (4: red,
  green, blue, alpha), up to 8 sets of picture places (2), up to 4 extra lists of 1 to 4 numbers. All numbers are 32-bit
  floats. `[code]`
- The triangles: numbers of 16 bits, as a strip or as a list of three per triangle. `[file]`
- How often it changes: never, now and then, or every frame. `[code]`

**A body part.** A mesh on a skeleton is cut into parts. Each part has: its own vertices as numbers of the body's
vertices; per vertex 1 to 4 weights and as many bone numbers of one byte; its own triangles. `[code]`

**A layout.** Which values a vertex holds, in which order, and how each is stored. It belongs to the shader, and the
game has 14 of them (`layouts.csv`). A value is stored as 1 to 4 floats or as 4 bytes. `[code]`

**What changed.** For a mesh that changes now and then the caller names the groups: places, normals (with both
tangents), colours, picture places, extra lists, triangle numbers. `[code]`

## The output

- The rows: bytes per vertex, and all rows or only the range that changed.
- The triangle numbers, and whether they are a strip.
- What to draw: first number, how many, and the vertex that counts as number 0.
- Per shared buffer: which piece belongs to which mesh.

## The rules

1. Values stand in the layout's order without gaps. The size of a row is the sum of its values. `[code]` One layout,
   rain, keeps its extra value in rows of its own, in a second buffer. `[code]`
2. A value is copied bit for bit when its number of floats is the same. `[code]`
3. A list with more numbers than the layout asks: the last ones are dropped. With fewer: the rest is 0. `[code]` It did
   not occur in the game, apart from the weights. `[measured]`
4. **Weights are always stored as 3 floats.** The fourth is not passed on. With one or two, the missing ones are 0. `[code]`
5. **Bone numbers are 4 bytes in the order given**; missing ones are 0. `[code]` The game does not check them: a number past
   the last bone goes to the card, and with a weight of 0 nothing of it is seen. `[code]` So such a number is fine when its
   own weight is 0, and becomes 0 in the row; with another weight the part is damaged and refused. `[own]` In the game's own
   files it does not occur `[file]`; the files of mods were not looked at.
6. In a body part, vertex *i* takes all its values from the body's vertex that the part names for *i*, except weights and
   bone numbers: those are the part's own, already in its order. `[code]`
7. A body part has as many rows as vertices of its own. The parts of one body share nothing. `[code]`
8. Triangle numbers are copied as they are. In a body part they already count the part's own vertices. `[file]`
9. Only rows of the vertices in use are made. None in use: nothing to make and nothing to draw. `[code]` The triangles in
   use are a number of their own, which the game knows: the caller hands over only those, and the part draws all it gets.
   They may name any vertex of the mesh, not only those in use. `[code]`
10. A mesh that never changes is made once. One that changes every frame is made each time it is asked for. For the third
    kind only the named groups are written; the other bytes of the row stay as they were. `[code]`
11. The number of vertices grows, or the layout changes: everything is made again. `[own]`
12. **A value the layout asks for and the mesh does not have** is filled with a fixed value: 1 for colours, 0 for the
    rest. `[own]` About one mesh in five has no colours `[file]`, and other values are missing too: four in five of the missing values held
    whatever was in memory. `[measured]` The game tells the shader by a constant whether to
    use colours. `[code]` The picture must not depend on this value.
13. A mesh without a layout (menus, simple shapes) gets: place, normal if it has one, colour if it has one as 4 bytes,
    and its picture places, at least one set. `[code]` The bytes of the colour are blue, green, red, alpha, each the
    number times 255 and rounded. `[code]` Numbers below 0 or above 1 are cut off. `[own]`
14. A mesh can be drawn with a second layout. In the game this is about one draw in twenty, land above all, and the
    second layout then always holds only values that stand in the first one at the same place, so one set of rows serves
    both. `[measured]` The part says whether that is so. If not, the mesh gets a second set of rows. `[own]`

## How much there is `[file]`

Counted in all 9612 files. The game refuses six of them. Five old marker models hold 7 of the lists, and an old minotaur
holds 2 of the meshes with a skeleton, in 76 parts. For the part it makes no difference.

| | |
|---|---|
| Models | 9612 |
| Meshes without a skeleton | 40,612: 40,036 strips, 576 lists |
| Strips per mesh | always 1 |
| Meshes with a skeleton | 1959, in 2441 parts, each with 4 weights per vertex |
| Vertices together | 16.9 million; no mesh has more than 32,767 |
| Triangle numbers of the strips | 28 million; as lists they would be 85 million, so strips stay strips `[own]` |
| With colours | 34,734, of which 6562 all white; without 7837 |
| With tangents in the file | 3: the game works them out itself, and passes them as extra lists |
| Changes: never / now and then / every frame | 6401 / 35,997 / 173 as the file says; the game changes this while loading |

Mods go further: the part must take 65,535 vertices per mesh and refuse more with an error. `[own]`

## Threads and time

- Any number of threads may make rows at the same time, each for its own mesh. `[own]` Models load on several threads.
- The caller gives the memory to write to, which may be slow to read back: write each byte once, in rising order, and
  never read it. `[own]`
- The wished speed: at least 1 GB of rows per second on one core. `[own]`
- Damaged input (a triangle number past the last vertex, a list shorter than the mesh, a bone number past the last bone that has a
  weight)
  gives an error and no rows. Never a crash. `[own]`

## Shared buffers `[own]`

Today every mesh that does not change has a vertex buffer and an index buffer of its own. Large shared buffers save the
card's driver a change of buffer per draw, and are needed later to draw many copies in one call. So:

- Meshes with the same row size may share one vertex buffer. The place of a mesh is a whole number of rows.
- The part hands out and takes back pieces, and knows nothing of the card. A piece given back is free again only when the
  caller says that the card is done with it.
- Tested with a million random hand-outs and returns: no overlap, and no more than a quarter lost in holes.

## May be better than now `[own]`

- **Smaller vertices.** Most rows are 72 bytes, of which 16 for the colour. A second, optional way of storing: colour in
  4 bytes, normals and tangents in 4 bytes each, weights in 4 bytes. That makes 72 into 36 and 88 into 44
  (place 12, weights 4, bone numbers 4, normal 4, colour 4, picture 8, two tangents 8). It changes
  the picture in the last bits, so it has its own switch, and comes after the exact way works.

## How it is checked

1. `cases.json`: 16 small cases with the bytes that must come out. Made from the rules above by `make_cases.py`, with
   made-up numbers: nothing in them comes from the game or from the old program, so they may go into the repository.
2. The builder's own tests: random meshes, every layout, damaged input, threads, hand-outs.
3. In the game, by Septim: a development build makes every mesh in both ways and compares the bytes; differences are
   listed by rule. The only ones allowed are those of rules 12 and 13. Then one still picture old against new with
   `vibctl ab`: no pixel may differ.
