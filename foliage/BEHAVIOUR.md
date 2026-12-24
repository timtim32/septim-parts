# Leaves and trunks: what the part must do

Written by the builder in own words, after the first versions of the describing side (24 December 2026): one page for the
picture, one for the shadows. Where they differ from this page, they count.

Marks: `[code]` found in the present program by the describing side, `[counted]` counted in recordings of the running game,
`[card]` seen in pictures that the graphics card made, `[measured]` single surfaces put through the present way by the
describing side, `[own]` our choice.

## In short

The part holds the shaders for trees near the player, and what a program needs to feed them. A leaf, its branch and their
shadows must move together, so all of them take the wind from one place. `[own]`

Not its work: growing a tree and choosing its level of detail (`trees`), the rows of a mesh (`geometry`), far trees and the
flat picture of a tree, and what reads the shadow maps.

## A leaf

A flat card of two triangles, with holes. All four corners have the same place in the mesh: the middle. `[code]` The rest comes
from four leaf values:

| Value | Meaning |
|---|---|
| 1 | share: how far the leaf gives way to the wind, 0 to about 0.6 |
| 2 | wind group: 0, 4, 8 or 12 |
| 3 | the whole part, 0 to 47: which corner in the list of the tree. Behind the point: the shade of the leaf |
| 4 | size, 1 to 1.75 |

- **At rest** a corner lies as far to the right of the middle and up as the list says, times the size. In a shadow map "right"
  and "up" face the light, so that a leaf throws its full shadow; in the picture they face the player. `[code]`
- **It rocks** in its own plane and **rustles** about the upright axis of the tree. Both are a pendulum, never further than
  the strength given, an angle in radians. A phase of 2 is one whole swing. The cards do not swing together. `[code]`
- **A pixel counts** when the alpha of the picture times 255 is above the cut-off, 84 to 252. `[code]` `[counted]`

How the swing is spread over the cards is free. Here the phase of a card follows from its place in the tree. `[own]`

### Its light in the picture

What a leaf gives back is its picture times the light on it. `[code]` `[card]` Colours are light and may be above 1.

- **The sky's** light falls on every leaf alike. **The sun's** goes by the cosine of the angle between the way the leaf faces and
  the sun: nothing from behind. Both are less by the shade of the leaf. `[measured]`
- **Corners lean outward,** so that a flat card looks like a small round tuft. The way a corner is lit is the way the leaf
  faces plus 2.5 times the way to that corner. That way is taken from the list of corners in the tree's own space: right is
  the second axis of the tree, up the third. So the light does not change when the player walks around the tree. `[code]`
  The rule was found from the angles that the describing side measured.
- **A lamp,** at most one: by the same angle, and by 1 less the square of the distance as a part of its reach. The shade does
  not count. Distance and way are those of the corner after wind and turning. `[measured]` `[card]`
- **Our own light** `[own]`: a soft round crown, and light that comes through the leaves against the sun. The program gives the
  shares; 0 is none.

## Trunk and branches

- **Colour:** the bark picture, less by the shade of the point, 0.5 to 1. This holds for sky, sun and lamp. `[code]`
- **Bumps:** the bump picture says for each pixel which way the bark faces: half is nothing, red goes along bark right, green along
  bark up, blue along the facing, made 1 long after reading. Those three directions come with each point of the mesh. They are not
  always square to each other or 1 long. `[counted]` The way to a light is measured against each of them as it is, and what comes
  out is made 1 long, or round bark gets too dark between its corners. `[own]` Bumps show in the light of sun and lamp, not in
  that of the sky.
- **Sun and lamp** by angle and distance as on leaves, here for each pixel. That comes out up to 5 % brighter than today, and
  smoother. `[own]`
- **Shine,** on some bark close by: a spot where the bark throws the sun toward the eye. It is the cosine, to the given power, of
  the angle between the way the bark faces and the middle between sun and eye. The alpha of the bump picture says how much shines.
  It lies over the bark, so neither colour nor shade makes it less, and is never above 1. `[measured]`
- **Where the bark turns from the sun the shine dies out:** to nothing at 120 degrees. Today it falls by a third at once at 78
  degrees. Here that is spread from 73 to 84 degrees. `[own]`
- **All in one draw.** Today a trunk is now and then drawn as light, then shine, then fog. Those must land on exactly the same
  depth, so replace all draws of a trunk at once. `[own]`

## Fog

None up to the near distance, all at the far one, an even rise in between, over the finished colour. The distance of a point is
its depth, counted longer toward the edge: times the root of 1 + x² + y², where x and y are 1 at the sides of the picture. It
must be the fog of everything around the tree. `[measured]`

## What a program can hang in `[own]`

| | Leaves | Trunks |
|---|---|---|
| The sun's shadow | takes the sun's share, and the light through the leaves wholly | takes the sun's share and the shine |
| The sky's light by direction | - | in place of the plain one |
| The lamp's shadow | - | takes the lamp's share |

So sky, sun and lamp stay apart until the end of the pixel half. What a program needs around that `[code]`:

- **A call before everything else,** also before a leaf throws a pixel away: a shadow works out its place from how things change to the pixels
  beside it, and after a hole that cannot be trusted.
- **How much a shadow could take,** along with the question. Reading a shadow is dear, and there is no need where no sun arrives.
- **At the end of a trunk** how much of the light was sun, without shine and before the colour of the bark. What darkens corners later wants to
  know it.

## Wind

In this order, for every point of a tree `[code]`:

1. Septim's own wind, from the place of the point. For a leaf that is the middle of its card, and the whole card moves along.
2. The matrix of the wind group, as far as the share says.

The other order looks as good, but then everywhere: trunk, leaves and both shadows.

**The shadow of a trunk bends with it.** Today it stands still while the shadow of its leaves moves; that is a fault and not a look to keep, so there
is no recording to hold it against. At rest it is as good as a solid thing. `[counted]` `[own]`

The phases stay small: the program takes off whole swings. `[code]`

## Settings of a draw

- Depth test "nearer or same", depth written, no bias, no mixing, both sides drawn. `[code]` `[counted]`
- The picture lies half a pixel to the right and down, as on the page of `shadows`. `[card]`
- The colour picture repeats, and is read smoothly, also between its levels, with up to 8 samples on edge. `[code]`
- A shadow map has no colour beside it, and a shadow must work in any rectangle of a larger picture. `[own]`

## Good is

| Shadow | At most off |
|---|---|
| Corners at rest | 0.002 pixel, and 0.000001 of depth |
| Pixels at rest | 1 in 10, or 10 pixels |
| Corners that swing | the largest swing that the strengths allow, and 0.5 unit |
| The middle of a card, on average over 16 moments | 0.05 unit |
| The size of the swing | 8 % |
| Swing of each card for itself | at least 45 % |
| Covered area while it swings | 10 %, its middle 1 pixel and 2 units of depth |

| Picture, as a part of the middle brightness | Leaves at rest | Leaves that move | Trunks |
|---|---:|---:|---:|
| Covered pixels that differ | 5 % | 8 % of the area | 5 % |
| The colour of the whole | 2 % | 4 % | 6 % brighter, 2 % darker |
| Blocks of 8 x 8 pixels, on average | 3 % | 10 % | 6 % |
| Single pixels, on average | 10 % | - | 10 % |
| How pixels differ from their block | - | - | 5.5 % |
| Corners | 0.01 pixel | - | 1 pixel |

Single points of light: 2 % of the brightest light in the point. Of the 80 of trunks, four may be further off, where the shine
ends.
