# Overlays: what the part must do

Written by the builder in own words, after the description of the describing side (24 December 2026). Where that page
differs from this one, it counts.

Marks: `[code]` found in the present program by the describing side, `[card]` seen in pictures that the graphics card
made, `[point]` known numbers in, colour out, measured by the describing side, `[own]` our choice.

## In short

The part holds the shaders for what lies over a thing, or stands for one:

| What | Laid over the picture |
|---|---|
| **Small things:** flames, sparks, smoke, dust, halos, beams of light | adds, adds all, mixes or covers |
| **Glow:** magic that runs over a body or a thing | adds, mixes, or brightest |
| **Blood on a body:** a small mesh of its own that moves with the bones | darkens |
| **Blood on a wall,** or on any thing without bones: up to 8 stains | darkens |
| **Mirror:** on glass, gems and polished metal | adds all |
| **Bending:** a thing that is not seen but shifts the picture behind it | replaces the picture |

- **Adds:** colour times alpha on top. **Adds all:** colour on top, whatever the alpha. **Mixes:** by the alpha.
  **Brightest:** for each colour the brighter one, whatever the alpha. **Darkens:** what is there, times (the colour,
  and 1 less the alpha).
- **Glow, mirror and blood on a wall are the thing drawn once more,** on exactly the same corners, also with bones. They
  write no depth and take no light and no lamps. Only the glow takes fog.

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

## Glow

Two parts that add up. All numbers come from the effect. `[point]`

- **Edge:** where the surface, with its bumps, turns from the eye: (1 less the cosine of that angle), to the power
  "narrow". The edge colour times that; and its alpha times that. A surface that looks away from the eye does as if the
  eye were straight across.
- **Pattern:** a picture that lies around the thing like a sleeve. Up once in 40 units; around twice in a full turn, 0
  at +y, a half at +x, 1 at -y. The move is added to both. With bones it goes by the place before them, so the pattern
  sticks to the skin.
- The strength of the pattern is the alpha of the picture times that of the fill colour. Its colour is the picture
  **and** the fill colour, times the strength. No picture: white, 1.
- **Alpha:** that of the edge and the strength of the pattern. So the alpha of the edge does not weaken its colour, but
  laying it over the picture does.
- **A colour may be below 0** and then takes light away. Only what is seen in the end is not below 0. `[card]`
- Fog takes the colour and leaves the alpha.

## Blood

One picture with four stains, two by two. A place outside a stain is held at its edge. Strength is how fresh it is.
Where the alpha is 0 nothing is drawn.

- **On a body:** the strength of the corner times that of the draw. Colour times the strength, alpha times the strength
  **twice**. `[point]`
- **On a wall:** each stain is thrown from a place in a direction. It is 80 units wide and high, with the place that was
  struck in its middle. How much is left: 1 less the distance along its way / 256, before and behind; times (1 less the
  cosine between facing and way) to the power 10, where a side that looks to where it came from has all of it; times its
  strength and the alpha of the picture. `[point]`
- A later stain mixes over the ones before it by that number. The alpha is the sum, at most 1. In a thing with holes the
  alpha is multiplied by that of its own picture, the colour is not.

## Mirror

- The way to the eye, mirrored in the surface, in the world, looks up a cube picture. The bumps lean a tenth of what
  they say. `[point]`
- Added is that picture, times the alpha of the bumps, the strength, and the corner colour where the thing has it.

## Bending

The finished picture is read at another place: so far to the right and down, as a share of the whole picture. Only what
has nothing nearer before it bends. **Where the other place does not bend itself, nothing is shifted.** What the player
holds never bends.

- **A thing:** somebody hard to see, a ball of glass. How far its facing leans to the right of the screen, held at a
  tenth, and 0.9 times red of the bumps (from -1 to 1, held at a tenth) shift to the **left**; the same for up and green
  shifts **down**. Times the strength. Less far away: all of it up to 150 units, half at 900. The nearest surface
  counts. `[point]`
- **Air:** heat, the wave of a spell. Always a quarter of the picture, in the direction of red (left) and green (down);
  times the cosine between facing and eye to the power 4, and the strength; from 15,000 units on it halves with each
  doubling. The bumps stand upright before the eye, one picture in 300 units, and move slantwise. Layers mix. `[point]`

## Good enough `[own]`

As a share of the middle brightness; pieces under 500 pixels have the wider limit.

| | Usual | Small pieces |
|---|---:|---:|
| Pixels covered or not; with holes 5 % | 1 % | 3 % |
| Middle colour | 3.5 % | 5 % |
| Blocks of 8 by 8 pixels, on average | 4 % | 7 % |
| Single pixels, on average | 10 % | 12 % |
| Corners, in pixels | 0.01 | 0.01 |

Single points: 0.02 for colour and alpha, 0.004 for places in pictures, 0.01 for the way of a mirror, 0.002 for a shift.
