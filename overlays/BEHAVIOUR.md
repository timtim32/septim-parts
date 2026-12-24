# Overlays: what the part must do

Written by the builder in own words, after the description of the describing side (24 December 2026). Where that page
differs from this one, it counts.

Marks: `[code]` found in the present program by the describing side, `[card]` seen in pictures that the graphics card
made, `[point]` known numbers in, colour out, measured by the describing side, `[own]` our choice.

## In short

The part holds the shaders for what lies over a thing, or stands for one. Built now: **small things**, which are flames,
sparks, smoke, dust, halos and beams of light. Still to come: mirror, glow, blood and bending.

Not its work: where the pictures of fire and smoke are (`particles`), how they turn to the eye, and which numbers an
effect has at a moment.

## Small things

One picture, and one colour that is known at the corners and spread. No bumps, no shine, no lamps, **no fog**. `[card]`

- What comes out is the picture times the colour at the corner, and the alpha of the picture times the alpha at the
  corner. `[point]`

| The draw | Colour at the corner | Alpha at the corner |
|---|---|---|
| is not lit | the corner colour | that of the corner colour |
| is lit | own colour, and the corner colour times the light on top; at most 1 | that of the corner colour |
| has no corner colours, not lit | white | 1 |
| has no corner colours, lit | own colour, and the light on top; at most 1 | solid |

- **The light** is that of the sky, and that of the sun by the angle to the facing of the corner. Without a facing or a
  sun there is no light, and only the own colour is left. So a flame is as bright at night as by day. `[card]`
- **The places in the picture** may be turned and shifted. `[card]`
- **Laid over the picture:** adds (colour times alpha on top), adds all (colour on top, whatever the alpha), mixes, or
  covers.
- Many small pictures in one draw lie over each other in the order of their triangles. They hide behind nearer things,
  and most write no depth. `[card]`
- With a cut-off, pixels with that alpha or less are left out.

**What a program can add** `[own]`: a last word on each pixel, for a soft edge where a puff touches a wall, and for
drawing what mixes and writes depth in two rounds.

## Good enough `[own]`

As a share of the middle brightness; pieces under 500 pixels have the wider limit.

| | Usual | Small pieces |
|---|---:|---:|
| Pixels covered or not; with holes 5 % | 1 % | 3 % |
| Middle colour | 3.5 % | 5 % |
| Blocks of 8 by 8 pixels, on average | 4 % | 7 % |
| Single pixels, on average | 10 % | 12 % |
| Corners, in pixels | 0.01 | 0.01 |

Single points: 0.02 for colour and alpha.
