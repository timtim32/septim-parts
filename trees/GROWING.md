# Growing a tree: what is known

How the present program grows a tree from a file and a seed, as far as we found it, what each fact rests on and how
close our code comes. Everything here was found by comparing: measurements of the describing side (numbers that came
out of the present program), the game's tree files, and public descriptions of methods. Nothing was looked up in a
program's source.

Tags are the numbers in [FORMAT.md](FORMAT.md). Random numbers are counted from the first one that a seed gives.

- **[exact]**: it fits all measurements we have to about the last digit that the present program keeps.
- **[fits]**: it fits, but was tried on little, or not on all that the files hold.
- **Open** means what it says.

## How close the trunk is

| Compared | Largest distance of a ring | Middle case | Radius |
|---|---|---|---|
| Pine `treescotchpineforest`, 6 seeds | 0.002 | 0.001 | 0.0001 |
| Bush `shrubboxwood`, 5 seeds | 0.0001 | 0.0001 | 0.0001 |
| Oak `treeenglishoakforestsu`, 5 seeds | 0.003 | 0.001 | 0.0001 |
| Dead tree `dtree01`, 1 seed | 0.05 | | 0.0001 |
| A bare pine trunk, 200 seeds, with the variations of its file | 0.02 | 0.0004 | 0.0001 |
| The same, one value varying at a time, 200 seeds each | 0.04, see below | 0.0003 | 0.0001 |
| The same with other values of 6001, 90 trunks | 0.05 | 0.001 | 0.0001 |

In units of the game, for trunks of 40 to 1450 units. Two rows of the one-at-a-time series are worse: up to 0.3 when
only the start angle varies and 1.8 when only 6001 does. Those trunks stand almost exactly upright. There the
direction in which they lean is made from rounding, and the present program rounds to about seven digits where we keep
sixteen. A trunk that bends as in the files does not have this.

**The mesh.** Every point of the finest level was compared, for 26 bare trunks with other bulges and the 17 trunks of
the four species: 7602 points. Positions are off by 0.0005 in the middle case and 0.05 at most (the dead tree).
Tangents, picture places, wind weights and wind groups are the same to the last digit; normals to 0.0001, and up to
0.1 near the top, where a ring is no wider than the rounding. The triangles are the same, apart from some without an
area where the present program joins its strips.

**The first level of branches,** for the four species with the first seed of their record: 203 branches with 1129
rings.

| Species | Branches | Middle case | 99 of 100 rings | Largest distance | Radius |
|---|---|---|---|---|---|
| Pine | 110 | 0.0002 | 0.002 | 0.1 | 0.0001 |
| Oak | 50 | 0.001 | 0.003 | 0.004 | 0.0001 |
| Bush | 40 | 0.0001 | 0.0005 | 0.0006 | 0.0001 |
| Dead tree | 3 | 0.04 | 0.06 | 0.06 | 0.0001 |

The number of branches and their order are the same too. The 0.1 is one branch of the pine, see "Open". Without it the
pine is within 0.002.

## The random numbers [exact]

- The "minimal standard" generator of Park and Miller, `x = x * 16807 mod (2^31 - 1)`, shuffled through a table of 128
  numbers. The table is filled first, with 128 steps from the seed. For each number one step chooses a place in the
  table; what stands there comes out, divided by `2^31 - 1`, and one more step fills the place.
- Seed 1 gives the tree of seed 1200. That a seed of 0 does the same is our own choice.
- The size of the tree and the trunk each start from the seed, so they use the same first number.
- "Varies" below always means: plus the variation times a number from -1 to 1.

## Curves [exact]

- A curve is a row of Bezier pieces from point to point. The handles have the direction of the file, and its weight is
  their length.
- It is worked out in 500 places: place `i` holds the height at `i / 500`. When it is read, `x` is multiplied by 499,
  not 500, and the height between two places lies on a straight line. So a straight line from 0 to 1 gives 0.00998 at
  0.01.
- At 1 and above it is the height of the last point.
- The value is `low + height * (high - low)`. The bend (6000) uses the height itself, of the nearest place.

## The trunk

The trunk takes `high` of a curve that a branch reads by its place on its parent, because it has no parent.

| Number | For | How | |
|---|---|---|---|
| 1 | length | size times (6004 varies) | [exact] |
| 2 | direction | from -180 to 180 degrees | [exact] |
| 3 | start angle | 6007 varies, in degrees; -90 is upright | [exact] |
| 4 | strength of straightening | 6001 varies; one number for the whole trunk | [exact] |
| 5 | radius at the foot | size times (6005 varies) | [exact] |
| 6 | how strongly it follows the wind | 6002 varies | [exact] |
| 7 | **open** | drawn, no effect found | |
| 8, 9 | the bend at the foot | added to the direction and to the start angle, as large as the bend there | [exact] |
| 10 | radius of the first ring | see below | [exact] |
| 11, 12, then 5 further each time | bend at each next ring | two turns; 11 and 12 themselves are drawn and do nothing | [exact] |
| 13, then 5 further | radius of the next ring | 6006 varies, times the radius at the foot | [exact] |
| 14, 15, then 5 further | **open** | drawn, no effect on the path or the radius | |

- **Size:** ten times (2006 varies by 2007). [exact]
- **Rings:** 6009 pieces. Ring `i` of `n` stands at `(i / n)` to the power of 16002, as a part of the length. All
  curves are read at that part. [fits] for the powers 1, 1.65 and 2; 0 is in 12 files and was not tried.
- **Straightening,** at each ring before its bend. With `a` the angle from upright, the trunk turns toward upright by
  `strength * 2 * (2 * v - 1) * b * (1 - a / 180)`, where `v` is the value of 6017 there, and `b` is `a` itself, or
  `180 - a` when the trunk points down. Below a half it turns away. More than `a` is possible, and then it swings to
  the other side. [exact]
- **Bend,** at each ring but the first: around the trunk's own two side axes, one after the other. The most is the
  variation of 6000, in degrees, times the height of its curve there. The axes turn along with every turn of the
  trunk, so nothing twists by itself. [exact]
- **The trunk's height for collision** is its length times 6010. [fits] The width is that of the first ring, without
  its bulges. [exact]

## The mesh around the trunk

- **Points:** 6008 around each ring, and the first one again at the end. A ring stands at right angles to the
  direction the trunk takes *from there*, bend and all. The top ring bends too. [exact]
- **Normal:** the cross product of two lines: between the two neighbours in the ring, and between the points above and
  below (at the foot and the top the point itself and its one neighbour). [exact]
- **Tangents:** the way around the ring, and straight back along the trunk. Bulges do not change them. [exact]
- **Picture across:** 6013 times around each ring. It turns by 15003 on the way to the top, to the one side for an
  even seed and to the other for an odd one. [exact]
- **Picture along:** 6014 times over the whole trunk, downwards. When 15002 is 1 it starts at 6014 times (-0.5 less the
  trunk's direction in degrees, number 2). [exact]
- When 6016 is 0, 6014 counts for the size of the tree instead of the length of the trunk. [fits], seen in one trunk
  only.
- **Wind weight:** 6002 (varied by number 6) times 6003 at that place times the place itself, 0 to 1. The **wind
  group** is the seed modulo 4. [exact]

## The first level of branches

- **How many:** 6012 of the trunk, times the length of the trunk as a part of the tree's size, rounded down. [exact]
- **Order and seeds:** each branch has a row of random numbers of its own. The seed of branch `k`, from 0, is that of
  the tree plus `3 * (k + 1)`. So a branch does not depend on those before it. What the two seeds in between are for
  is open. [exact]
- **Place:** the first number of the row, from 0 to 1. For the first branch alone it is 0.85 plus 0.1 times that
  number, so there is always one near the top. It counts between 6010 and 6011 of the trunk, as a part of the trunk's
  length. [exact]
- Then come the same numbers as for a trunk, from its number 1 on, with the same use, and the rings are made in the
  same way. [exact]
- **Curves:** where the trunk takes `high`, a branch reads the curve at its place between 6010 and 6011: 0 is the
  lowest branch that is possible, 1 the highest. [exact] for the length, the radius, the start angle and the strength,
  all without a variation: none of the four files has one there that counts.
- **Radius:** never more than 0.85 of the trunk's radius at that place, on a straight line between two rings and
  without bulges. 6006 of the branch comes on top. [exact]
- **Start:** on the trunk's line, straight between two rings. The branch takes over the three directions of the lower
  ring. They turn around the forward one by the direction (number 2), then the bend at the foot is added as an
  ordinary bend, and then the branch leans over by the start angle, around its second side axis. [exact]
- The trunk follows the same rule when it starts out lying down, and 6007 of -90 sets it upright.

## The bulges at the foot [exact]

They are the same for every seed of the tree. Their numbers come from 16013, through the `rand()` of Microsoft's C
library: `x = x * 214013 + 2531011`, and bits 16 to 30 are the number, divided by 32767.

- The first number, times 360, is where the first bulge stands, counted from the first point of a ring.
- Then four numbers for each of the 16003 bulges: place `p`, width, length, height.
- Bulge `i` of `n`, from 0, stands `360 / n * i * (p + 16004 * (1 - p))` degrees further than the first.
- Its width to one side is 16005 varied by 16006, in degrees. Its length is 16010 varied by 16011, as a part of the
  trunk. Its height is 16008 varied by 16009, as a part of the radius.
- To the side it falls off as `(1 - angle / width)` to the power of 16007, upwards as `(1 - place / length)` to the
  power of 16012. The heights of bulges that overlap are added up.

## Open

1. Number 7, and 14 and 15 at each ring. Two curves have a variation without a place yet, 6003 and 6017, so those are
   probably theirs. The variation of 6017 is not 0 in the trunk of 6 files and in the first branches of 6.
2. 6015, which is 0 in 3 blocks, and whether 6016 works as written above.
3. A branch at the very end of its range: one that started at 0.999992 of it is 0.1 of 128 units longer than ours. A
   curve may be read a little differently there. This is one branch in a hundred thousand.
4. For the branches: the mesh, the picture places, the wind weight and the wind group. Only their rings were measured.
5. How the branch dimming darkens the points.
6. The next levels of branches, the leaves, and the coarser levels of the mesh.
