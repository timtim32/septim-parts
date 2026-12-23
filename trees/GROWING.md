# Growing a tree: what is known

How the present program grows a tree from a file and a seed, as far as we found it, what each fact rests on and how
close our code comes. Everything here was found by comparing: measurements of the describing side (numbers that came
out of the present program), the game's tree files, and public descriptions of methods. Nothing was looked up in a
program's source.

Tags are the numbers in [FORMAT.md](FORMAT.md). Random numbers are counted from the first one that a seed gives.

- **[exact]**: it fits all measurements we have to about the last digit that the present program keeps.
- **[fits]**: it fits, but was tried on little, or not on all that the files hold.
- **Open** means what it says.

- **[own]**: our own choice. The aim is a tree that looks as good as the original, not the same one (BEHAVIOUR.md), so
  where a rule stayed hidden the simplest thing that looks as good was taken.

## How close it is

All 371 trees that the game's records can grow, 139 files, were grown and compared with the measured ones. Four of the
files were used to find the rules; the others only showed where a rule was not complete.

| Over 371 trees | |
|---|---|
| Height | off by 3.2% at most |
| Width | off by 15.4% in one bush, whose widest leaf has another place, and by less than 10% in all others |
| Outlines | 99% the same on average, 78% in the worst tree |
| Leaves in the finest level | the same number in 288 trees |
| Trunk height and width | the same |

The trunk radius, up to 128 units high, is the same in 360 trees when the stem nearest to the foot is taken. The other 11
are bushes with many stems, where the measurement took another one. That stem is in our tree as well, with the same
radius.

| Four species, one seed each | Pine | Oak | Bush | Dead tree |
|---|---|---|---|---|
| Branches, all in the same order | 685 | 1069 | 429 | 12 |
| Distance of their rings, middle case | 0.0002 | 0.001 | 0.0002 | 0.06 |
| Largest distance | 0.3 | 0.005 | 0.0006 | 0.1 |
| Leaves, ours and measured | 246, 246 | 838, 840 | 89, 89 | none |
| Points of the branches, ours and measured | 949, 929 | 1377, 1377 | 308, 308 | 2314, 2314 |

Distances are in units of the game. A bare trunk was also compared for 200 seeds with the variations of its file: 0.02
at most, 0.0004 in the middle case. Trunks that stand almost exactly upright can be further off, up to 1.8: the
direction in which they lean is made from rounding there, and we round less than the original.

The mesh of 43 trunks was compared point by point, 7602 points: positions are off by 0.0005 in the middle case and
0.05 at most. Tangents, picture places, wind weights and wind groups are the same to the last digit. The mean wind
weight in each eighth of the height is the same for branches and leaves, to 0.001 in nearly all of the seventeen trees
of the four species.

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

## The mesh around a trunk or branch

- **Points:** 6008 around each ring, and the first one again at the end. A ring stands at right angles to the
  direction the trunk takes *from there*, bend and all. The top ring bends too. [exact]
- **Normal:** the cross product of two lines: between the two neighbours in the ring, and between the points above and
  below (at the foot and the top the point itself and its one neighbour). [exact]
- **Tangents:** the way around the ring, and straight back along the trunk. Bulges do not change them. [exact]
- **Picture across:** 6013 times around each ring. It turns by 15003 on the way to the top, to the one side for an
  even seed and to the other for an odd one. [exact]
- **Picture along:** 6014 times over the whole trunk, downwards. When 15002 is 1 it starts at 6014 times (-0.5 less
  the trunk's direction in degrees, number 2). [exact]
- When 6016 is 0, 6014 counts for the size of the tree instead of its own length. [fits], seen in one trunk only.

## Branches

- **How many** grow on a trunk or branch: 6012 of its level, for one as long as the tree is large. In floats, in this
  order: `length * (6012 / size)`, rounded down. The rounding decides over one branch more or less. [exact]
- **Order:** depth first. After each branch come those that grow on it. [exact]
- **Seeds:** each branch has a row of random numbers of its own. The seed of branch `k` on a trunk or branch, from 0,
  is that of its parent plus `3 * (k + 1)`. So neighbours share seeds, and the same twig can appear on two of them.
  [exact]
- **Place:** the first number of the row, from 0 to 1. For the first branch on each parent it is 0.85 plus 0.1 times
  that number, so there is always one near the end. It counts between 6010 and 6011 of the parent. [exact]
- Then come the same numbers as for a trunk, from its number 1 on, with the same use, and the rings are made in the
  same way. [exact]
- **Curves:** where the trunk takes `high`, a branch reads the curve at its place between 6010 and 6011. [exact]
- **Radius:** never more than 0.85 of its parent's radius at that place, without bulges. 6006 comes on top. [exact]
- **Start:** on the line of its parent, straight between two rings. It takes over the three directions of the lower
  ring. They turn around the forward one by the direction (number 2), then the bend at the foot is added as an
  ordinary bend, and then the branch leans over by the start angle, around its second side axis. [exact]
- The trunk follows the same rule: it starts out lying down, and 6007 of -90 sets it upright.
- The last block of a file is no level of branches, but the twigs under the leaves.

## Leaves

- A leaf sits at the end of a twig, which is not drawn. Twigs grow on the last level of branches. How many: as for
  branches, but in floats as `6012 * (length / size)`. [fits]: wrong in one tree, where the rounding goes the other
  way.
- The row of the branch goes on after its rings. A twig takes four numbers: its place between 6010 and 6011, its
  length (6004 of the last block, varied), its direction, and its card. It stands at 60 degrees to its branch. [exact]
- **Card:** `N = floor(number * 1,000,000)` in floats. There are two cards for each leaf kind, plain and mirrored, and
  the leaf takes card `N` modulo their number. [exact]
- **Room:** a new leaf is left out when an earlier one is closer than 3007 times the longer side of the new one's
  card, in x, in y and in z. A box, not a ball. The card's size here is that for a tree without its size variation.
  When 3008 is 2 this counts for the whole tree, [exact], and when it is 1 for the leaves on one branch of the trunk.
  [fits]
- A leaf that is kept takes two more numbers, one that is left out does not. [exact]. We use them to vary its light.
  See Light.
- **Blossoms:** a kind with 4000 only grows on branches that start beyond 3000 of their parent, with a chance of 3002,
  for which we take the last three digits of `N`. [fits]: exact in number for two of seven bushes, 5 to 14% off in the
  others.
- **Size:** 4005 times ten times 2006, without the variation. 4004 is the point of the card that sits on the twig, and
  mirroring turns it as well. [exact]
- 10002 counts the height in the texture from below; we give it from the top. From left to right a card shows its picture so
  that the point 4004, counted from the left of the picture, is on the twig. [exact]

## Levels of detail

- **Branches:** the leaves hide the thin ones, so few are drawn. All stems are sorted by surface, and drawn from the
  largest on until the next one starts beyond 9012 of the whole surface; 9008 in the coarsest level, evenly between
  the two for others. When that is 0 there is nothing. The trunk is a stem like the others. [fits]: the same number of
  points in most trees.
- **Leaf cards** are `1 + i * 9009` times as large in level `i`. [exact]
- **Which leaves** a coarser level keeps is [own]: 0.63 of those of the level before, less the part 9010. The numbers
  follow the measured ones, to about 15%. The original grows other leaves for each level. Ours are a part of the same
  ones, spread evenly, so nothing hops when a level fades into the next.
- **Changes:** with `n` branch levels, they change at equal steps of nearness. `m` leaf levels and the distant picture
  divide the way into `m + 1` equal parts, and fade from 9003 before each change to 9003 after it. [exact]
- How strong the two levels are during a fade is [own]: the new one is there fully before the old one starts to go.

- **A mesh of the game** holds 65,535 points, as many triangles, and 16,383 leaves. [code] When a level has more, its thinnest
  branches are left out, and leaves evenly over the crown. [own] The largest tree of the game has 5,473 points.

## Wind

- A trunk's weight is 6002 (varied by number 6) times 6003 at a place, times the place itself. [exact]
- What grows on it has the weight of its parent where it starts, all along its length. When 22000 is 1 its own part
  comes on top: `w + own * (1 - w)`, with `own` its 6002 times its 6003 at the place. A leaf has the weight of its
  branch at the foot of its twig. [exact]
- The group is the tree's seed modulo 4. [exact]
- 11002 is the level at which all this starts. Lower levels stand still, and each branch of that level has the group
  of its own seed. [fits], from what a change of 11002 did.

## Light

Every place in the crown has a depth `x`, which says how much of the way out is still left. It is 1 where the crown begins
at the trunk and 0 at the tips.

- For something that grows at the part `r` of the way from the first place where its parent carries something (6010) to the
  last (6011), `x` is that of the parent times `1 - r`. The trunk has 1. So `x` goes down with each branch on the way, and
  with each step along it. [exact]
- **The shade of a leaf** is `1 - d * (1 - (1 - x)^3)`, with the dimming `d` of the record or 3010, or 0 when 3009 is 0. Then
  times `1 + v * (2 * u - 1)`, and 1 at most, with `v` from 4002 and `u` the second of the two numbers the leaf takes.
  [exact]: held against the 2676 leaves of seven trees that stand in the same place, never off by more than the 1/255 in which they were
  measured.
- **Where the light on a leaf comes from:** straight away from where a branch starts. 3001 says which: 0 is the leaf's own
  branch, 1 the one that carries that, and so on down to the trunk. [exact] In the redwoods 1 is the trunk, so all their
  leaves are lit from above.
- 4002 also turns that direction a little for each leaf. How is [own]: up to `v` to each of two sides. In the seven trees the
  middle is 0.34 to 1.11 times `v`, with ours 0.80.
- **The shade of the bark** is `1 - d * y`, with `d` the dimming of the record and `y` how dark the place is. It has a rule
  of its own, not that of the leaves:
  - The trunk below the first place where something can grow (6010) has `y = 0`, so the bare trunk is in full light. From
    there to the last place (6011) `y = 1 - r^2`: darkest where the crown begins, and in full light at the top. [exact]
  - A branch on the trunk starts with the `1 - r^2` of its place, one on another branch with `y * (1 - r)`, where `y` is that
    with which its parent starts. Along a branch `y` goes evenly to 0 at its end. [exact]
  - Held against 13,774 rings of trunk and branches of seven trees, never off by more than the 1/255 in which they were
    measured, with one exception. In the original the lowest ring of a trunk is as dark as can be, also under a bare
    trunk, and the next ring, 11 to 69 units higher, is in full light. We give that ring full light too. [own]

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

Nothing here keeps a tree from looking right.

1. Number 7, and 14 and 15 at each ring. 6003 and 6017 have a variation without a place yet, so those are probably
   theirs. The variation of 6017 is not 0 in 6 files.
2. 6015, which is 0 in 3 blocks. 9004, 9013 and 9014, 16014 and 3003 to 3006.
3. The leaves of the bushes with 3008 of 1, which are up to a fifth off in number.
4. A branch at the very end of its range: a curve may be read a little differently there.
5. The picture places, tangents and wind groups of branches were not measured, only those of trunks.
