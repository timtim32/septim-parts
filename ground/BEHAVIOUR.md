# Ground, far ground and grass: what the part must do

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
- **Grass** is one draw with many copies of a tuft. Each stands, leans, turns, sways and shines a little differently.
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
- **A weight above 1 counts as 1,** and it is held at the corner, before it is spread. A few corners of the game's meshes have one, up to 1.27. `[card]`
- **First light, then cover.** Each layer has its own bumps, and its light is worked out with those. `[point]`
- All layers use the same place in their pictures, and all repeat. The corner colour goes over all of them. `[card]`
- A piece says which layers it has. Most have 3 to 6 with the lowest, some 2, some 9. `[counted]`

## Light

Sun and sky as on things: the way to the sun belongs to the corners. Different are:

- **No shine,** and no upper limit, unless the program asks for one: see "Light that stops at 1". Never below 0. `[point]` `[own]`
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

## Grass

One draw is one kind of tuft with a list of up to 228 copies. A forest has 178 such draws, 40,584 tufts of 20 to 35 triangles; the largest tuft
has 108. `[counted]`

- **A copy** says where its root is, how it stands, how large it is (width and height apart), how the slope below it lies, how much of the light of the
  sun it shows, and how late it is in the round of the wind. The tuft is first scaled, then turned, then put in its place, and then comes the wind.
- **Forward is right and up together,** and as long as those two make it. A tuft whose "up" is not 1 long is wider that way too. `[tried]`

**Wind.** The push is flat, to the north and back, in a smooth wave. It grows with the square of the sway, so the root stands still: with strength
100 a corner of sway 0.25, 0.5, 0.75 and 1 goes 6.3, 25, 56 and 100 units. "Late" is added to the moment. Tufts beside each other have nearly the
same one, so waves run over the field. The strength is 5 to 125 units, by the weather. `[code]`

**Light.** `[point]`

- The sun by the angle of the slope below the tuft, or for some kinds of the tuft's own corner, which turns along. Times the corner colour, times the
  brightness of the copy. The same on both sides of a blade.
- The sky takes neither the corner colour nor the brightness.
- No bumps, no shine, no lamps, no upper limit.

**Holes and fading.**

- Where the alpha of the picture is not above the cut-off there is nothing. All the rest is solid, whatever that alpha is. `[point]`
- A whole tuft fades in a straight line between two distances, near by and far away, by where its root is. `[point]`
- **Not as in the game: the distance is the true one.** The game counts the depth twice, so a tuft in the middle of the picture was gone at 1 / 1.41 of the
  distance that its setting names, and one at the edge farther away. Tufts at the edge came and went when the player turned. Now
  both numbers are divided by 1.41, and it does not matter where the player looks. `[own]`
- Fog is worked out at the corners and lies over the light. It leaves the alpha alone. `[point]`
- Grass is mixed over what is there, is tested for depth and writes depth. Both sides are drawn. `[code]`

## The shadow of tree crowns

Under trees the old game lays a picture of leaves over ground and grass, that takes light of the sun away. It is not a real shadow: it does
not know which tree stands where the sun comes from. It belongs to the old look only, where Septim's own shadows of the sun are off. So
it is off unless the program asks for it, and then nothing else changes. `[own]`

For red, green and blue apart: **what is left of the sun = 1 + strength x mask x (pattern - 1)**. The **mask** says from 0 to 1 how much crown there
is above a place, and the **pattern** is a colour from 0 to 1: leaves with light between them. The strength is 1 on ground, and on grass a
number of the player. `[code]`

| Sun 1 from straight above, sky 0.2, all white, strength 1 | Comes out |
|---|---:|
| Mask 0, any pattern | 1.2 |
| Mask 1, pattern 0, 0.5, 1 | 0.2, 0.7, 1.2 |
| Mask 0.5, pattern 0, 0.5, 1 | 0.7, 0.95, 1.2 |
| Mask 0.8, pattern 0.25 | 0.6 |

- **Only the sun gets less:** not the sky, lamps, glow or fog. `[point]` `[code]`
- The same for all layers of a piece. `[card]` The far picture and the far ground do not have it. `[code]`
- In the mirror of water it is there as outside it. `[code]`

Both pictures lie flat on the world, seen from above; height and slope do not count. `[point]`

- **Mask:** once over the loaded square, usually 20480 units wide, with north at the top. Smooth, without smaller sizes, held at the edges. `[counted]`
- **Pattern:** repeats every 512 units, or what the player has set, and lies the other way round: down goes north. Smooth, also between the sizes,
  with up to 8 samples when seen on edge. `[card]` It sways a little, by two numbers that are the same for the whole picture. The program
  works them out. When the 512 is 0 there is no shadow. `[code]`
- **On grass** the place is that of the blade, after its turn and the wind, and not that of the root. One tuft can be half in the light. `[point]`
- The picture of a tuft does not repeat, or there are blades that do not belong there. That holds for all grass. `[card]`

## Light that stops at 1

For a player who has "Bloom" or "None" in place of HDR. It is off unless the program asks for it, and without it nothing changes, to the last bit. It
is for ground and far ground; whether grass has it is not known. From the describing side, 26 December 2026; the last row of the table follows
from what it says.

- **On the ground, for each layer:** the sky, the sun after its shadow and what comes on top are added up, and that is held between 0 and 1, for
  red, green and blue apart. Only then come the corner colour and the colour of the layer.
- **On the far ground** the light of the sun is held at 1 by itself first, and then the sum. That shows only where the sky takes light away.

| One white layer, no fog: sky | Sun times how it falls | Off | On |
|---|---|---|---|
| 0.3, 0.3, 0.3 | 0.5, 0.5, 0.5 | 0.8, 0.8, 0.8 | 0.8, 0.8, 0.8 |
| 0.4, 0.4, 0.5 | 0.8, 0.6, 0.4 | 1.2, 1.0, 0.9 | 1.0, 1.0, 0.9 |
| 0, 0.1, 0 | 1.5, 1.5, 1.5 | 1.5, 1.6, 1.5 | 1.0, 1.0, 1.0 |
| -0.4 | 1.5 | 1.1 | 1.0, and 0.6 on the far ground |

Not measured, so our choice: `[own]`

- **Lamps** are in the sum. A lamp adds nothing where the sun gives 1 already, and many lamps together give no more than 1.
- **Glow** comes on top and is not held: it is light of the layer itself, and lava has to stand out from the ground in the sun.
- **The far picture** on a piece does as the far ground, so no line shows where they meet.
- **The shadow of tree crowns** comes before it, as each shadow of the sun. **Fog** comes after it and is not held.

In the game, with clear weather, 17.7 % of the pixels differed at 12:00 and 0.2 % at 7:00 and 23:00: only slopes that face a high sun get more
than 1.

## What Septim adds itself

A shadow of the sun that may tint what is left, shadows of the lamps, light of the sky by direction, and light such as that of lava. They are
for the ground as a whole: worked out once for a pixel, with the shape of the ground, and given to every layer. Grass takes only the shadow of the
sun. When they are off, this page holds. `[own]`

## Good enough

The limits of the describing side, as parts of the middle brightness: `[own]`

| | Ground, far ground | Grass | Pieces under 500 pixels |
|---|---:|---:|---:|
| Pixels covered or not | 1 % | 8 % | 3 % |
| The colour of the whole | 2 % | 3.5 % | 5 % |
| Blocks of 8 by 8 pixels | 2.5 % | 4 % | 7 % |
| Single pixels | 7 % | 10 % | 12 % |
| Corners | 0.01 pixel | 0.01 pixel | 0.01 pixel |

Single points: at most 2 % of the brightest light in the point, and for grass at most 0.1 unit from where the corner must be. No recording has the hills in the mirror of water, more than one lamp, or glow
with a lamp; nor grass that fades, that is upright, or that is lit by its own corners. The single points have those three.
