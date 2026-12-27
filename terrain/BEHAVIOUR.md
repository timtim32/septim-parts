# Terrain: what the part must do

Written by the builder in own words, after the page of the describing side of 27 December 2026 about the ground. Where that
differs from this page, it counts.

- `[file]`: seen in the game's own files.
- `[measured]`: the running game gave it.
- `[code]`: only read by the describing side, not tried. **All answers for a point are `[code]`,** but for the ground that
  one walks on.
- `[own]`: our choice.

Lengths are game units, 70 are a metre; x goes east, y north, z up. What counts in numbers stays as the old game has it, also
its faults; what is only seen or heard is repaired.

## Cells and squares

- A cell is 4,096 wide: `cell = x / 4096`, to the next whole number below, and the same for y. So a point on a border
  belongs to the cell in the east or in the north. `[code]`
- It has 33 by 33 heights, 128 apart, in rows from the south to the north and in each from the west to the east. The last
  row and column are the first of the next cell. `[file]`
- Between them are 32 by 32 squares. **Inside a cell a point on a line belongs to the square in the west or in the south**:
  the other way round than at the border of a cell. On the first line there is none before it. `[code]`
- The test for that looks at the whole number only, so what lies less than 1 behind a line still belongs to the square
  before, and its triangle goes on. In ordinary country that is less than 1 unit off, in Tamriel never more than 14. This
  stays. `[code]`

## How a square is cut

In two flat triangles. A square is even when its column + row is even.

| Ground | Cut |
|---|---|
| what one sees | by turns: even ones from the south-west to the north-east, odd ones across that `[code]` |
| the answers for a point | the same `[code]` |
| what feet, things and arrows meet | every square as an even one `[measured]` |

- By turns, an even square has the half below the cut where x > y inside the square, an odd one the half above it where
  x + y > 128. On the cut the height is the same, and the slope is that of the other half. `[code]`
- So in 65 of 100 odd squares somebody stands a little over or under what he sees: more than 8 in 11, more than 32 in 1 of
  800, at most 496 in Tamriel. `[file]`
- **Which cut counts for what stands in one place** of the part. The user chooses later, with pictures. Until then it is
  as in the game.

## Height and slope

The height of the flat triangle through its three corners, and the angle between that and level ground. A square with the
corners south-west 312, south-east 320, north-west 352, north-east 400:

| Place in the square | Even: height | slope | Odd: height | slope |
|---|---:|---:|---:|---:|
| 64, 64 | 356 | 26 | 336 | 17.7 |
| 96, 32 | 338 | 32.1 | 328 | 17.7 |
| 32, 96 | 354 | 26 | 344 | 17.7 |
| 10, 100 | 347 | 26 | 343.875 | 17.7 |
| 128, 40 | 345 | 32.1 | 345 | 36.1 |

## Kinds of ground

A cell has four quarters: south-west, south-east, north-west, north-east. Each has 17 by 17 corners of its own; those in the
middle belong to two and may say different things. A quarter has one lowest kind and up to 8 layers over it, with a share for
each corner. What they leave of 1 belongs to the lowest kind; that can be less than 0. `[file]`

**What looks the same comes together** before anything else: the shares are added to the layer that lies lowest, and a layer
that looks as the lowest kind goes away, so that its share falls to that. Whether two look the same is said by the name of
the picture, capitals or not. The kind is that of the lower one, also when the other has another material. `[code]`

The kind at a point is **that of one corner, not a mixture**: `[code]`

1. Of the three corners of its triangle the nearest. The fourth of the square never counts. Equally near: first the one that
   is not on the cut, then the southern one on it, then the northern one.
2. There, of the quarter of that corner. On the lines in the middle of a cell that is the western and the southern one.
3. There the layer with the largest share, of equal ones the lower. It must be more than what is left for the lowest kind,
   else it is that.

Repaired: in the old game a point less than 1 beside a corner got the wrong one west and south of the middle of the world.

## Water

One flat height for a whole cell. There is some only when the lowest corner of the ground lies under it; equal is not enough.
`[code]` That is so in about 15,510 of 33,550 cells outdoors. `[file]`

## Where nothing is

No ground, or one without heights: flat at -2048. With no ground at all it is earth, and the water at 0 lies over it. A
ground without heights still has its own kinds. `[code]`

## Which cells live

5 by 5 cells around one in the middle. `[measured]` The middle is not always the cell that he is in: it moves when he is 4,096
or more away from its middle point, in x or in y, and then his cell is the new middle. `[code]` So nothing happens when he goes
to and fro over a border, and there are always 6,144 units of ground around him.

| He is at x | 10240 | 12288 | 14335 | 14336 | 12287 | 10241 | 10240 |
|---|---:|---:|---:|---:|---:|---:|---:|
| Middle | 2 | 2 | 2 | 3 | 3 | 3 | 2 |

The next cells are asked for beforehand. The old game does so 2,048 from the middle point `[code]`, here it is 1,536: at the
corner of a cell he can go over a border in the same moment in which the middle moves. `[own]`

## Not here

What the files hold and which one wins is the work of [records](../records), how the ground is drawn that of
[ground](../ground), and how somebody goes over it that of [walking](../walking). What a kind of ground does, such as the sound
of a step, belongs to who asks. What comes back after days is in [state](../state).
