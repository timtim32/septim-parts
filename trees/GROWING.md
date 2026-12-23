# How a tree grows, as found so far

How the present program turns a file and a seed into a trunk, found from measurements only: files went in, numbers came
out. Tags are those of [FORMAT.md](FORMAT.md). `[measured]` rests on the measurements of the describing side, `[file]` on
the game's files, `[doc]` on public descriptions, `[own]` is our choice.

**State:** the random numbers and the curves are found. The path of a trunk is exact when 6001 is 1. Not done: other
values of 6001, the bulges at the foot, branches and leaves.

## The random numbers

The method is the "minimal standard" generator of Park and Miller, with its numbers shuffled through a table. `[measured]`

1. The state starts as the seed. One step makes it `16807 * state` modulo 2147483647 (2^31 - 1).
2. The first 128 steps fill a table of 128 places.
3. A draw takes two steps. The first, times 128 and divided by 2147483647, rounded down, chooses a place. The number
   there, divided by 2147483647, is the result. The second step takes its place.

Sources: S. K. Park and K. W. Miller, "Random number generators: good ones are hard to find", 1988, for the generator; the
shuffling is known as algorithm M in D. E. Knuth, "The Art of Computer Programming", volume 2. `[doc]` The code is ours.

### How well it fits

| What was measured, for the seeds 1 to 200 | Draw | Largest difference |
|---|---|---|
| Size, and length of the trunk (0 to 1) | 0 | 0.000001 |
| Radius at the foot | 4 | 0.0000003 |
| Radius of 12 rings, each on its own | 9, 12, 17, ... 62 | 0.000006 |
| Direction of the first point of the foot | 1 | less than 0.001 degree |

The measurements themselves have about seven digits. Another method that gives these 2,800 numbers by chance is out of the
question.

- **Seed 1 acts as seed 1200.** No other seed out of two thousand million gives its numbers. It is not an error in the
  measurement: every number of seed 1 agrees. Why is not known.
- A seed of 0, or one that is 0 modulo 2147483647, would give only zeros. It is given 1200 too. `[own]`, not measured.
- With two records that list no seed, the measurement asked for seed 1 and got the tree of the seed in the file (2005).
  The code does not do this yet.

### How it was found

- Tried without success, in all with straight and reversed numbers and up to 1,300 draws deep: the Mersenne Twister with
  six ways to seed it, the generators of three C libraries, `drand48`, four simple linear generators, the minimal standard
  with a small table in three sizes, a combined generator by L'Ecuyer, and Knuth's subtractive one.
- Then the numbers themselves: for the radius, seeds that are two apart differ by the same amount for some thirty seeds
  on end, and then by another. That is what a linear generator gives when a table stands between. The 14 different steps
  are the powers 58 to 64 and 122 to 128 of 16807, modulo 2147483647, to seven digits. The rest followed from asking, for
  each seed, which step of the generator its number is.

## Curves

`[measured]`, on the 13 rings of a bare trunk, whose radius follows curve 6006.

- Between two points runs a cubic Bézier curve. The handle at each point has the direction from the file, and its length is
  the weight.
- The curve is worked out in 500 places: place `i` holds the height at `x = i / 500`.
- **Read between two places**, on a straight line: at place `499 * x`. So a curve is read at 0.998 of where one would
  expect. From `x = 1` on it is the last point itself. This goes for the radius (6006) and for 6017.
- **Read in the nearest place**, `499 * x` rounded: this goes for the bend (6000).
- The value is `low + (high - low) * height`. A trunk uses only `high` of 6001, 6004, 6005 and 6007: those curves are read
  by the place on the parent, and it has none.

Checked afterwards on measured curves of 101 points each, which were not used to find this:

| Curves | Largest difference |
|---|---|
| The 45 different ones that the game's trunks have for 6006 | 0.00004 |
| 271 made-up ones | below 0.0001 |
| 53 other made-up ones, most with long handles | up to 0.93: **not alike** |

In the last group the handles are probably so long that the curve runs back on itself, and one `x` has several heights.
No trunk of the game does that, but a file from a mod could.

## The trunk

`v` stands for a number from -1 to 1: twice a draw, less 1. `n` is the number of segments (6009), and ring `k` stands at
`t = k / n` of the length. All of this is `[measured]`.

| Draw | Gives |
|---|---|
| 0 | Size: `10 * (2006 + 2007 * v)`. The random numbers then start anew from the same seed |
| 0 | Length: `size * (6004 + variation * v)`, so with the same number as the size |
| 1 | Direction: a whole turn. The first point of the foot lies a quarter turn before it |
| 2 | Start angle: `6007 + variation * v`; -90 is upright |
| 3 | Not known; perhaps the variation of 6001 |
| 4 | Radius at the foot: `size * (6005 + variation * v)` |
| 5 to 8 | Not known |
| 9 | Radius of ring 0: `foot * (6006 + variation * v)` |
| 10 + 5k, 11 + 5k | The two bends at ring k |
| 12 + 5k | Radius of ring k + 1, as for ring 0 |
| 13 + 5k, 14 + 5k | Not known; perhaps the variation of 6017 |

The trunk goes from ring to ring in straight parts of equal length. It carries a direction and two axes at right angles to
it. At each ring, ring 0 included:

1. **Straighten.** With `a` the angle from upright and `f` curve 6017 at `t`, turn toward upright by
   `2 * (2 * f - 1) * a * (1 - a / 180)`, in degrees. Nothing limits this: near the top of a trunk it goes past upright and
   swings back.
2. **Bend.** Turn about the first axis by the first bend, then about the second axis by the second. Each is at most the
   variation of 6000 times its curve at `t`.
3. Go on to the next ring.

### How close it is

| Compared | Places | Radius |
|---|---|---|
| Simple tree, 200 seeds, everything varying as in the pine | within 0.023 units, on a length of 775 to 1,755 | within 0.0001 |
| Simple tree, 200 seeds, one value varying: size, 6000, 6004, 6005 or 6006 | within 0.05 | within 0.0001 |
| The same for 6007 | within 0.31 | within 0.0001 |
| **The pine of the game**, seed 158398, which was not used to find anything | within 0.0002 | equal |
| The boxwood bush: 6001 is not 1 | first 3 of 9 rings equal, the top 16 units off | equal |
| The oak and the dead tree: bulges at the foot | not alike | not alike |

What is left in the simple tree comes mostly from rounding in the present program: a trunk that stands almost upright gets
an angle that is off by up to 0.02 degrees, and the straightening makes that larger. We keep our own, more precise numbers.

Width at the foot, over all 371 trees of the game: 121 are equal, and 130 are within the limit of 2 units. Of the 133
without bulges, 94 are equal. The other 39 are too wide here, by a factor that is the same for all seeds of a species.

## The same on every computer

`[own]` Sine, cosine and arc tangent of the standard library may differ in the last digit from one system to another. The
part has its own, made of steps that IEEE 754 rounds in one way, and a compiler may not join a multiplication and an
addition. A test compares all bits of one trunk with a fixed number.

## Not known yet

- What 6001 does at another value than 1. 52 of the 139 files have one, mostly 0 or 3.
- The bulges at the foot (16002 to 16013). 73 files have them. They change the radius, the middle of a ring and where the
  rings stand.
- Why some trunks are measured narrower. They have few sides, so it may be how the width was measured.
- What the draws 3, 5 to 8, 13 + 5k and 14 + 5k are for.
- Whether anything lies between a ring and the points on it, such as which way a ring faces at a bend.
- Branches and leaves: which random numbers they start from, and in which order they grow.
