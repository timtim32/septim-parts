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
