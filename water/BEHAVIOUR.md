# What the waves and rings of water must do

Written by the builder, after the page of the describing side. The surface of the water itself is not in this part yet.

A picture of waves tells for each spot of the water how it leans: red to +x, green to +y, blue up; 0.5, 0.5, 1 is flat. The rows run to +y.
It is 4096/3 units wide, so that three fit one piece of land exactly `[card]`, and fits to itself on all sides. The water itself stays a flat sheet.

## Waves

- Made anew for every picture, as a sum of sine waves out of a wind: its speed, direction, height, and a pace.
- Stronger wind makes longer and steeper waves. They run with the wind, never against it, most of them straight along.
- The height is folded: what comes below 0 is turned up, so that round hills lie between sharp creases.
- 128 by 128 dots, or 256 by 256 for fine water: the same waves.
- In the pictures of the old game green is turned round, to -y, for waves and for rings. Here that is a choice.

How much it leans, within 25 %, and how alike the dots are, within 0.12, at 8 dots 0.25: `[card]`

| | Day and night | Caves and forts | Lava | Full rain, sea | Recorded rain |
|---|---:|---:|---:|---:|---:|
| Speed, direction, height, pace | 5, 100, 0.15, 0.7 | 9, 35, 1, 0.7 | 15, 62, 4, 0.4 | | |
| Steepness to x, to y (middle of the squares, rooted) | 0.10, 0.06 | 0.31, 0.37 | 1.01, 0.72 | 0.07, 0.07 | 0.15, 0.15 |
| Degrees that half of the dots lean less than | 5 | 20 | 44 | 2.5 | 7.5 |
| 90 of 100 | 10 | 37 | 62 | 8.3 | 17 |
| Alike 1, 2, 4, 8 dots further to x | 0.53, -0.12, -0.17, 0.04 | 0.84, 0.54, 0.20, 0.08 | 0.85, 0.58, 0.28, 0.05 | 0.60, 0.03, -0.05, 0 | 0.59, 0.03, -0.06, -0.01 |
| to y | 0.82, 0.48, 0.11, 0.04 | 0.79, 0.42, 0.03, -0.13 | 0.91, 0.74, 0.49, 0.22 | 0.60, 0.03, -0.05, 0 | 0.59, 0.02, -0.04, 0 |

In time each wave runs as a real one of its length, but far slower: one of 1365 units needs 323 seconds for its own length at pace 0.7, one of 341 units
162 seconds, one of 85 units 81. `[code]` What a player sees move is the whole picture, which slides over the water; that is up to the surface.

## Rings

A sheet of 256 by 256 heights. In each step a dot is pulled towards its four neighbours; that changes its speed, and the speed its height. `[code]`

- 40 steps a second for rain, 30 for who wades: by time, never by pictures.
- A kind of water brings five numbers: pull, how much of the speed goes into the height, what is left after a step, how strong they show, and the size of a
  drop as a share of half the sheet.
- A drop puts its dots at 0.4 and their speed at 0, whatever was there. It is a square, 2.56 dots a side. `[code]` The highest dot after one drop of 2 by 2 dots:

| Steps | 4 | 8 | 12 | 20 | 30 | 40 | 60 |
|---|---:|---:|---:|---:|---:|---:|---:|
| Rain on the sea: 0.2, 0.5, 0.97 | 0.14 | 0.08 | 0.11 | 0.055 | 0.030 | 0.018 | 0.007 |
| Rain on others: 0.1, 0.6, 0.985 | 0.14 | 0.17 | 0.11 | 0.079 | 0.052 | 0.041 | 0.023 |
| Wading in the sea: 0.4, 0.6, 0.94 | 0.14 | 0.07 | 0.055 | 0.026 | 0.010 | | |
| Wading in others: 0.4, 0.6, 0.985 | 0.17 | 0.10 | 0.096 | 0.066 | 0.040 | | |

- **Drops:** 266 a second on the whole sheet in full rain, 224 in a thunderstorm, less in the same share while rain comes up or goes. `[counted]` The full rain in
  the table is worked out for that. The recorded one looks like 1200: in the old game everyone who stands in water seems to add drops, and that is not copied.
- **Rain** fits to itself on all sides and lies where the waves lie. The waves run over into the rings when it starts, and back when it is over.
- **Who wades** is exactly in the middle of a sheet of their own, 1024 units wide, not on a whole dot. At a step the last sheet is read as far away as
  they went, in parts of a dot, mixed between the four dots around, height and speed alike. So the rings stay where they are in the world, and get a
  little softer at each step: that makes the older arms behind a swimmer soft. Who stands still moves nothing, and nothing gets softer. `[code]`
- They press a strip over the last half of the way of that step, with straight ends. It is 3.8 dots wide, 15 units, for every kind of water; who stands still
  presses nothing. `[code]` It always goes at least half a dot across or down, whichever is more: straight along the dots a shorter one would lie between
  them, and somebody slower than 120 units a second would make no rings. `[own]` In the old game they do make them, down to 45 units a second at least. `[measured]`
- Towards the edge of the sheet, from 0.4 to 0.5 of its width from the middle, it is held flat.
  Fresh rings are steep, more than 80 degrees at the line itself; a second after somebody stops in the sea at most about 30 to 50 are left. `[own]` How much
  of it is seen is up to the surface.
