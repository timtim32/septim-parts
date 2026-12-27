# Sun shadows: what the part must do

Written by the builder in own words, after the first version of the describing side (24 December 2026). Where the two
differ, that version counts.

Marks: `[code]` found in the present program by the describing side, `[counted]` counted in recordings of the running
game, `[card]` seen in depth pictures that the graphics card made, `[own]` our choice.

## In short

For the shadows of the sun, everything that throws one is drawn into two to four square pictures, seen from the sun.
Only the depth counts: how far away the nearest thing is. Lamps do the same with six squares each. The part holds the
shaders for that, and what a program needs to feed them. Leaves are in `foliage`, with the leaves of the picture itself,
so that a leaf and its shadow move together. `[own]`

The shadow of a person or animal in the original look is a matter of its own: see the chapter at the end.

Not its work: which maps there are and where they lie, what is drawn in them, and what reads them.

## What is drawn into

- An empty map is 1 everywhere; 0 is nearest. The nearest thing wins, and one that is just as near may replace it.
  `[code]`
- No colour, stencil, mixing or moved depth. Both sides of a triangle are drawn, unless the player chose otherwise.
  `[code]`
- The pixel in column c and row r holds the depth at exactly c, r, and not at the middle of the pixel. So the picture
  lies half a pixel to the right and down. What reads the maps counts on it. `[card]`
- What is nearer than the nearest depth of the map is cut off. A map of the sun begins far before the world that it
  serves, and with a lamp it is usually the lamp itself. `[code]`
- It must work in any rectangle of a larger picture, and without a colour picture beside it. `[own]`

## The shapes

A corner goes through "to screen": a matrix of four rows, the place as a column with 1 as its fourth number. For the sun
the last row is 0, 0, 0, 1; for a lamp it is not. `[counted]`

| Shape | What it does more |
|---|---|
| Solid | nothing |
| With holes | a pixel counts only when the alpha of the colour picture passes the cut-off. Nothing else has a say in it: no colour of a corner, no fading `[code]` |
| Body | at most 18 bones of three rows. A corner is the weighted middle of where its four bones put it. Three weights are given; the fourth is what is missing from 1, and may be a hair below 0 `[counted]` |
| Body with holes | both |

- **The cut-off** is a whole number from 0 to 255. The alpha is first brought to the nearest whole step of 255 and then
  compared `[code]`: so "above 84" is from 84.5 on, just as "at or above 85", and "the same as 84" is from 83.5 to 84.5.
  An alpha of exactly the cut-off is left out by "above", and always lies half a step from the border.
- **The test** is "above" in nearly every draw, rarely "at or above" or "the same". `[counted]` The file of an object
  can name any of eight: also below, at or below, not the same, always and never. `[code]` "Always" is a solid thing,
  and "never" and "above 255" draw nothing.
- The picture repeats, and is read smoothly, also between its levels, with up to 8 samples for a surface seen on edge:
  the player's setting. `[code]`
- **The same corner must land on the same spot in every shape,** or light shines through where two meshes touch. So all
  shapes work out "to screen" in the same way. `[own]`

## Good is

| | At most off |
|---|---|
| Corners | 0.002 pixel, and 0.000001 of depth |
| Without holes | 1 pixel in 200; the depth 0.00003 |
| With holes | 1 pixel in 10, or 10 pixels: cards read pictures a little differently |

It need not be equal to the last bit: nothing is drawn twice into a map with a test for "equal". `[code]`

Bytes of numbers for a draw: 64 for a solid thing, 68 with holes, some 400 to 930 for a body. It was 289, 317 and 4,119.
`[counted]`

## The shadow of a person

Of 27 December 2026, after a page of the describing side. Marks as above, and `[measured]`: by the describing side, in pictures of the
running game with the shadow on and off.

Every person or animal gets a lamp of his own, close to him. What his body hides from it gets darker by a share of all its light, the same for
red, green and blue `[measured]`:

    share = 0.59 x counts x left x (1 - fog) x (1 - (d / R)^2), never below 0

- `s` is half the longest side of a box around his body: 65 for a person. The lamp stands 2.5 x s from its middle, never more than 640. `d` is the way
  from the lamp, `R` is 7.5 x s. `[code]`; for a person `[measured]`.
- `counts` is 0.4 x (red + green + blue) of the light, kept between 0.8 and 1. `[code]`
- `left`, by the way from the eye to the lamp: 1 up to 15 x s + 200, and 0 from 15 x s + 400 on, in a straight line. `[measured]`

**Where the lamp stands.** Toward the sun or the moon, but the height of that way is at least 0.75 before it is made 1 long again, so never lower than 37
degrees. `[measured]` A lamp of the world within reach pulls it: `w = 1 - (far - s) / reach`, kept between 0 and 1. Its way counts for w, and that of the
sun for 1 - w; and all of these are added, each times its w. So are the colours. Indoors the light of the room stands for the sun. `[code]` The lowest height
counts there too `[own]`: in the inn that was measured it makes 0.003.

**Who has one.** The player first, when he is seen from outside, then who is nearest to him, not to the eye; as many as the player asks for, 0 to 10,
apart for outdoors (2) and indoors (4). `[measured]` It comes in 1 second and goes in 1 second. `[code]` Not who is invisible, a ghost, or rides: horse and
rider throw one together. `[code]`, `[measured]`

**On what:** ground, things, stone, bark; on grass and on himself only when the player asks for it. Not on other people, water and what is under it, leaves, and what is
far away. `[measured]` What stands between is not asked: a place behind a wall is darkened as well. `[code]`

**In which order.** Over the fog, less where there is more of it: that is the (1 - fog) above. Only the ground loses its share before it gets its fog. `[measured]`
Before water, smoke and rain. `[code]` Two shadows are multiplied, and so are a crown and a person. `[measured]`

**The edge** is up to 2.4 units wide from 10 to 90 %, as the player chose, and sharp without. `[measured]` What one can see through lets light through.
`[code]`

**Ours** `[own]`:
- What stands between him and his lamp stays light: it is not hidden by him.
- Who has a shadow counts as a twentieth nearer, so two who stand as far do not take turns. The order is made anew in every frame.
- The lamp turns around him by at most 3 radians a second, so a jump of the light is none of the shadow.
- What one can see through does not shade who wears it.

**Good is:** what is left of the light within 0.02 outdoors and 0.05 indoors, the outline within 4 units, and the same to the eye.
