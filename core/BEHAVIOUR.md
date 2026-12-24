# Core: what the mathematics must do

Written by the builder in own words, after draft 2 of the describing side (23 December 2026). Where the two differ, that
draft counts.

Marks: `[seen]` measured with the present functions as a closed box, `[code]` found in the present program by the describing
side, `[book]` general mathematics, `[own]` our choice. Without a mark: `[seen]`.

## In short

Points, colours, matrices, turns, placements, balls, planes, and some loose numbers. All of it is ordinary mathematics in floats
of 32 bits. Four things are not in a book: which way a positive angle turns, what happens at the borders, how exact it has
to be, and how things lie in memory.

## How exact

**The same bits**, on ARM as measured there and on x86_64 as measured there. The outcome of these gets into a save, or a script
asks for it: `[code]`

- points: everything but the three directions below
- matrices: about an axis, from angles, multiplying, turning points, placing arrays of points, the inverse, small numbers to
  zero, and everything per number
- turns: from and to a matrix
- placements: multiplying, the inverse, placing a point, comparing
- balls: around points, around two others, and placing one
- loose numbers

The last digit then depends on how a sum is written. ARM may round a product and a sum in one expression once, and x86_64 rounds
twice. So these functions are built like the game, with `-O2`, no fast mathematics and nothing said about contraction.

**One in a million** of the largest number in or out, but never asked to be less than 0.000001: the other turns, placements
with missing parts, colours, planes, views, the meeting of balls, directions square to others, and a matrix from an angle and
an axis. Yes and no are the same, except on the border itself. Angles from a matrix may be 0.000015 radians off, and principal
axes 0.00001 of the matrix.

Some of these do reach a save, such as the bones of a dead body or an arrow in flight. They are pictures of something
that moves and depend on the length of every frame, so nobody can count on their last digit. `[own]`

## Numbers in general

- Angles are in radians. What is no number goes through a sum as usual. Minus zero equals zero, but where the bits count
  it is another answer.
- Equal is the plain comparison of each number, without a tolerance.
- A new point, matrix, turn, placement or ball holds anything. A new colour is black with alpha 0, a plane is all zeros, and a
  placement with missing parts misses everything. `[code]`

## Loose numbers

- The largest float is the game's "endless", and not the real one.
- Arcsine and arccosine outside -1 to 1 are as at the border, and what is no number counts as -1.
- The smaller and the larger of two: when neither is, it is the second.
- Random numbers come from one number of the game's own `rand`, 0 to 32767: from 0 to 1 or from -1 to 1, in even steps, with
  both ends possible. Taking more of them would move all that follow.

## Points

- To length 1, with the old length as the answer: a length of 0.000001 or less, and no number, gives zeros and 0. Callers
  use it as "did it have a direction".
- The direction of a point has no such limit; only zeros give zeros. The present one is up to 0.4% too long, and exactly 1 is
  best.
- The direction of a cross product has the limit again. When two directions are less than 0.001 radians apart, nothing can be
  asked of it.
- Some direction square to another: times the axis along which it is smallest.

## Matrices

Nine numbers, row after row. A matrix turns a point as a column, and A times B does first B.

    about x = 1  0  0      about y = c  0 -s      about z = c  s  0
              0  c  s                0  1  0                -s  c  0
              0 -s  c                s  0  c                 0  0  1

**This is the opposite of most books**, and the direction of the game itself. From three angles they are multiplied in the order
of the name, and the angles are always given as x, y, z.

- **Back to angles:** the middle one of the name lies from -pi/2 to pi/2. When it is at an end there are many answers: then the
  last is 0, the first does all the turning, and the answer says so. Only asked of a matrix that purely turns.
- **The inverse** is not there when the determinant is within 0.000001 of 0, border included. That also holds for a sound matrix that
  makes things a hundred times smaller. Keep it.
- **Small to zero:** what is 0.00000001 or less in size becomes 0.
- **Placing an array** often gives another last digit than turning a point and then adding.
- **Turning directions back** uses the transpose, so it goes the other way than placing points with the same matrix. Callers count
  on it.

## Turns

Four numbers, w first: the cosine of half the angle. a times b does first b.

- **Two families turn opposite ways.** A turn about an axis and its matrix follow the books. The matrices about an axis, from
  angles, and from an angle and an axis do not. Callers have worked around it everywhere, so it stays.
- **From a matrix:** w is positive when it is over one half in size, and otherwise the largest of x, y and z is.
- **To an angle and an axis:** the angle from 0 to 2 pi. When x, y and z together are shorter than 0.001 everything is 0. The
  logarithm leaves them as they are then, and so does the way back when the sine is smaller than that.
- **Length 1:** four zeros stay zeros. The present one gives no numbers there. `[own]`
- **Between two that are exactly opposite** there is always a turn too. They are the same turn, so it is the first up to the
  middle and the second after it. `[own]`
- **Between two:** at even speed. It does not choose the short way; the caller changes a sign first. The present one goes nearly at
  even speed: at most 0.04 degrees off up to 90 degrees between the two, 0.14 at 120, 0.84 at 150 and 2.4 at 180.
- **The bent way** and its helpers are those of Shoemake. `[book]`

## Placements

A point p goes to (matrix p) size + move. The inverse counts on a matrix that purely turns; size 0 gives endless numbers.

**With missing parts**, for animations. A missing part has -3.4028235e38 in its first number, and a turn has it in x and not in w.
Model files hold them so. `[code]`

- One under another: size and turn are there when both have them. For the move, that of the second is turned when the outcome has
  a turn, and made larger by the size **of the outcome**. That differs from whole placements. Keep it.
- Added up: each part by itself, when both have it.
- What is endless or no number is not taken over when a part is set. `[code]`

## Colours

Limiting puts what is above 1 at 1 and leaves what is below 0. Brightness is 0.31 red, 0.36 green and 0.32 blue, so white is
0.99.

## Shapes

- **Plane:** distance = normal times p, **minus** the number. A ball is on a side when it does not reach over the plane; just touching
  it counts as being on that side.
- **Ball around points:** the middle is that of the smallest upright box, and not that of the smallest ball. Without points all
  zeros.
- **Ball around two:** when one holds the other it is that one, unchanged. When the middles are less than 0.000001 apart it has
  the first middle.
- **Two balls that move:** when they touch already it is at time 0, halfway between the middles. Otherwise the point lies on
  the first ball.
- **View:** the camera looks along column 0, up is column 1 and right is column 2. Six planes with normals inwards, in the
  order nearest, farthest, left, right, top, bottom. In a flat view the sides stand where the numbers say; otherwise they
  go through the camera, and the numbers count at a distance of 1.

## In memory

Floats of 32 bits without gaps, aligned to 4 bytes, and everything may be copied byte by byte. Saves, model files and the
graphics card take them as they are. `[code]`

| | Bytes | Order |
|---|---|---|
| Point of 2, of 3 | 8, 12 | x y z |
| Matrix | 36 | row after row |
| Turn | 16 | w x y z |
| Placement | 52 | matrix, move, size |
| With missing parts | 32 | move, turn, size |
| Colour | 12, 16 | red green blue alpha |
| Ball, plane | 16 | middle and radius, normal and number |
| View | 28 | left right top bottom nearest farthest, and flat as one byte |
| Planes of a view | 100 | six planes, and 4 bytes that say which are used |
| Rectangle | 16 | left right top bottom |

## Speed

Points and matrices are used in the hottest places. Nothing may be slower than now, over arrays of 10,000 or more. `[own]`

## Not part of this

Boxes with axes of their own, and curves. Of what the present functions can do, the part leaves out what nobody uses:
adding a scaled point, scaling and dividing colours by each other, and a quick arctangent.
