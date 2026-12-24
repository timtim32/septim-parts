# The surface of water and lava: what it must do

Written by the builder in own words, after the first version of the describing side (24 December 2026). Where that differs from this
page, it counts.

Marks: `[code]` found in the present program by the describing side, `[counted]` counted in recordings of the running game,
`[card]` seen in pictures that the graphics card made, `[point]` measured by the describing side on single points with known numbers,
`[tried]` found by the builder: the points and the recorded draws come out right this way and not another, `[own]` our choice.

Making the waves and the rings stands in [BEHAVIOUR.md](BEHAVIOUR.md).

## In short

Water is a flat sheet that never moves up or down. Waves are a picture that says how the surface leans at a spot. Looking down one sees
the water's own colour, looking along it a mirror. Outside, water hides what is under it; only near a shore it gets clear. Lava is
the same sheet without mirror and sun.

Not its work: making the pictures that come in (waves, rings, mirror, depth), the world under water, and which kind of water lies where.
The numbers of a kind come in, for a mod can bring any. `[counted]`

## Words

- **level distance**: from the eye to the spot, without the height. **True distance**: with it.
- **calm**: what the level distance leaves of the waves. *left* = 1 - distance / 8192, never below 0; calm is *left* times itself. `[tried]`
- **up**: the cosine of the angle between the way to the eye and how the spot leans: 1 for looking straight at it, below 0 from behind.

## How a spot leans

The wave picture holds it: red to +x, green to +y, blue up, and half is nothing. `[card]`

1. Red and green go down by *calm*, blue stays. So waves of 10 degrees are 7.7 at 1000 units, 2.6 at 4000 and flat from 8192 on. `[point]`
2. Around somebody who wades the rings come in: a second picture that covers the round patch once. They get 1 less the distance to the middle as a part
   of the radius, at most 0.9, times how strong they are. **Rings are not calmed by the distance**, only the waves under them are. `[tried]`
3. Only the direction counts then. `[tried]`

## Water from above

- **How much it mirrors:** *straight on* + (1 - *straight on*) x (1 - up) to the fifth. *Up* counts as 0 where the spot leans away. `[tried]`

  | Looking down, degrees | 90 | 45 | 30 | 20 | 10 | 5 | 2 |
  |---|---:|---:|---:|---:|---:|---:|---:|
  | Straight on 0.15, as by day | 0.15 | 0.15 | 0.18 | 0.25 | 0.48 | 0.69 | 0.86 |

- **Own colour:** *up* of "shallow", the rest "deep". `[point]`
- **What is mirrored:** the mirror picture by its strength, and the tint for the rest. `[point]` It goes over the own colour by how much the water mirrors.
- **Where the mirror is read:** where the camera sees a place that lies to the side, by the way in which the spot leans, times 4 units and 2496 more at a
  level distance of 5000, in a straight line between and no more beyond. The picture stands upside down: its first row belongs at the bottom of the
  screen. There is no half pixel in it. `[tried]`
- **The sun** is added: the cosine between the way back of the eye's view and the way to the sun, to the power of the kind, times its light. It
  is not held at 1 and does not mind how much the water mirrors. A sun that is hidden is off altogether; there is no half. `[point]`
- **An own picture** (dirt, a crust) goes over that by its share, times *left*. It lies where the waves lie, moved by a tenth of
  the leaning. `[point]`
- **Fog** comes last and by the true distance, in a straight line from its near to its far end. This is another fog than that of things. `[point]`
- **Alpha** is how much the water mirrors, but never less than the least alpha of the kind. Fog does not change it. `[point]`

## The shore

A picture from above tells the depth: 0.4 is where water and land meet, 1 is 75 units deep or more. `[code]` With *d* from it and *dry* = 1 - (d - 0.2) / 0.35,
held between 0 and 1, the alpha becomes (1 - dry to the third) x (0.25 x (1 - d) + alpha x d). `[tried]` So nothing is left up to 0.2, and half at the
line. The colour knows nothing of the depth. `[point]`

The picture covers three by three pieces of land, 12288 units, with +y at its top. `[card]`

## Without a mirror picture

When the player has switched it off, or in a kind that wants none, something made up is added to the own colour: how much the water mirrors x strength x
(tint x (1 - strength) + own colour x strength). With the sun it is held at 1. `[tried]`

**In caves** the mirror is a cube that is always the same. Added is how much the water mirrors x strength x tint x (1 + tint) x the cube. It is read along
the way of the view after it has bounced, turned round, for its file is made that way. Held at 1; no sun. `[tried]`

## From below

- The own colour goes by the lower side: straight up is shallow. `[point]`
- The made-up mirror stands in, also outside. How much a spot mirrors goes by its upper side as ever, so a spot that is seen from below mirrors
  fully. `[tried]`
- **Alpha:** 0.75 right at the eye and 1 from 401 units on, in a straight line. The least alpha and the shore do not count. `[tried]`
- The game gives no sun there. `[code]` The shader would take one. `[point]`

## Far away

Four huge squares to the horizon, drawn before the water near by and only from above. The same, but flat, without own picture and shore. `[point]` `[counted]`

## Lava

- Deep, and shallow by twice how much the spot leans to +y, held between 0 and 1. From where one looks does not count. `[tried]`
- Then own picture and fog, as for water, and last the red, also that of the fog, times 1 + 0.2 x *left*. `[tried]`
- Alpha as for water. `[point]` No mirror, sun, shore or rings.

## The sheets

- Order: far water, patches of who wades, sheets near by. A patch leaves a mark where it drew, and the large sheet is not drawn there. `[counted]`
- All are mixed by their alpha, and tested for "as near or nearer". What has an alpha of 0 is not drawn and leaves no mark. `[card]`
- What is less than half covered must not write depth; so such a sheet is drawn in two halves. `[own]`
- A patch is 1024 units wide and lies 0.1 above the water. It is smaller when two stand close together. `[code]`
- Its rings come up in a second and go in five. `[code]`
- All water in a picture is of the same part, old or new: a seam is seen at once. `[own]`

## What a program hangs in

Seven things must stay open: `[own]` how a spot leans; the sun's spot; the shore; foam, between mirror and fog, that covers and makes more solid; the mirror picture, that the
program changes just before the first water is drawn, with *how much it mirrors* given out for one that is laid over later; the whole colour of
lava, and its red; and a shadow on the sun's spot. What is not used costs nothing.

## How good is good enough

The limits of the describing side `[own]`, as parts of the brightest colour in the middle of the piece:

| | Allowed |
|---|---:|
| Covered pixels that differ | 1 % |
| The colour and alpha of the whole | 1 % |
| Blocks of 8 x 8 pixels | 2 % |
| Single pixels | 4 % |
| Corners | 0.02 pixel |
| Single points: colour and alpha | 0.005 |
| Single points: where the mirror is read | half a unit, or 1 % |
