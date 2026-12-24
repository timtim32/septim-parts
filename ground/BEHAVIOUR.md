# Ground and far ground: what the part must do

Written by the builder in own words, after the first version of the describing side (24 December 2026). Where that differs from this
page, it counts, except where this page says "not as in the game".

Marks: `[code]` found in the present program by the describing side, `[counted]` counted in recordings of the running game, `[card]` seen in
pictures that the graphics card made, `[point]` measured by the describing side on single points with a known light, `[tried]` found by the
builder: the points come out right this way and not another, `[own]` our choice.

Light by angle, bumps and fog are those of [things](../things/BEHAVIOUR.md) and are not repeated.

## In short

- **Ground** comes in square pieces of 17 by 17 corners. A piece has one lowest layer and up to 8 on top: grass, sand, road, rock. Each has a
  colour picture and a bump picture, and a number for each corner that says how much it covers.
- Toward the end of the ground that exists in full, one large and coarse picture comes over it: that of the hills far away. So nobody sees
  where the one stops.
- **Far ground** is the hills behind that, with the same picture.
- The game draws a piece up to ten times: layers, lamps, glow, far picture, fog. Here it is **one draw**. `[own]`

Not its work: the shadows, the rows of a mesh, water, and marks on the ground such as blood.

## Layers

**From below to above, each covers what is there.** A layer of weight 0.25 leaves 0.75 of all that lies below it. The weights need not make 1
together, and the order counts. `[point]`

| Red at the bottom, green over it, blue over that; weights of green and blue | Red | Green | Blue |
|---|---:|---:|---:|
| 0.5, 0.5 | 0.25 | 0.25 | 0.50 |
| 1, 0.5 | 0 | 0.50 | 0.50 |
| 0.5, 1 | 0 | 0 | 1 |
| 0.25, 0.75 | 0.19 | 0.06 | 0.75 |
| 0.8, 0.8 | 0.04 | 0.16 | 0.80 |

- The weight is spread over the triangle in a straight line. Less than 1/510 is none. `[code]`
- **First light, then cover.** Each layer has its own bumps, and its light is worked out with those. `[point]`
- All layers use the same place in their pictures, and all repeat. The corner colour goes over all of them. `[card]`
- A piece says which layers it has. Most have 3 to 6 with the lowest, some 2, some 9. `[counted]`

## Light

Sun and sky as on things: the way to the sun belongs to the corners. Different are:

- **No shine,** and no upper limit. Never below 0. `[point]` `[own]`
- **A lamp falls off in a straight line:** 0.9 at a tenth of its reach, 0.5 at half, 0 at the end. `[point]` The place and right, up and facing are spread
  between the corners, and the way to the lamp is worked out at each pixel and is 1 long there. `[own]`
- **Glow** of a layer is a picture that is light by itself, times the colour of the layer, times the corner colour. No number of the
  material makes it more or less. `[point]`

**Not as in the game: a layer covers the lamps and the glow below it, as it covers all other light.** In the game those of the upper layers are
added at the end, and nothing covers them. So where layers mix, a lamp was too bright: white layers under a lamp of 0.5 gave 0.62 or 1, and
now 0.5. And cracks with fire shone through a stone that lies on them. `[own]`

## The far picture

It covers a piece by the distance from the middle of the loaded square, measured flat, and not from the eye: nothing up to 8192 units with the
usual 5 by 5 cells, half at 9216, all from 10240 on. The game hands over both ends. `[code]`

- Its light: the bump picture is seen from above, with red to the east, green to the north and blue up. How the ground leans does not count. `[point]`
- **No corner colour:** its shadows are in the picture. No lamps and no glow. `[point]`
- A noise picture repeats 20 times for each time that the far picture does, and only darkens: half is left where it is 0, all where it is
  1. `[point]`
- Fog lies over all of it. `[point]`

## What can be off

- **In the mirror of water** ground has only its layers with sun and sky, and fog: no lamps, no glow and no far picture, whatever the piece
  has. `[code]` `[card]`
- **Fog** is off for a piece that lies nearer as a whole than where it begins. The program knows that. `[code]`

## Far ground

- Light, picture and noise are those of the far picture above, from one and the same function. The shape of the mesh does not count for the
  light. `[point]`
- **Under the loaded square it must not be seen,** and there may be no hole at the edge. A corner inside that square, less 15 units on each side,
  hangs 2048 lower. The skirt between a corner that does and one that does not lies under the real ground. `[code]`
- **In the mirror of water** nothing is lowered. There the pixels up to 0.6 of the half width from the middle are left out, because the real
  ground is drawn there. `[code]`
- The game clears the depth after it. `[code]`

## What Septim adds itself

A shadow of the sun that may tint what is left, shadows of the lamps, light of the sky by direction, and light such as that of lava. They are
for the ground as a whole: worked out once for a pixel, with the shape of the ground, and given to every layer. When they are off, this page
holds. `[own]`

## Good enough

The limits of the describing side, as parts of the middle brightness: `[own]`

| | Allowed | Pieces under 500 pixels |
|---|---:|---:|
| Pixels covered or not | 1 % | 3 % |
| The colour of the whole | 2 % | 5 % |
| Blocks of 8 by 8 pixels | 2.5 % | 7 % |
| Single pixels | 7 % | 12 % |
| Corners | 0.01 pixel | 0.01 pixel |

Single points: at most 2 % of the brightest light in the point. No recording has the hills in the mirror of water, more than one lamp, or glow
with a lamp.
