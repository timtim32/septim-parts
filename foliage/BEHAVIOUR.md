# Leaves, trunks and flat trees: what the part must do

Written by the builder in own words, after the first versions of the describing side (24 December 2026): one page for the
picture, one for the shadows, and one for trees that are one flat picture. Where they differ from this page, they count.

Marks: `[code]` found in the present program by the describing side, `[counted]` counted in recordings of the running game,
`[card]` seen in pictures that the graphics card made, `[measured]` single surfaces put through the present way by the
describing side, `[worked out]` calculated by the describing side with a plain program, `[own]` our choice.

## In short

The part holds the shaders for trees near the player and for the woods far away, and what a program needs to feed them. A leaf,
its branch and their shadows must move together, so all of them take the wind from one place. `[own]`

Not its work: growing a tree and choosing its level of detail (`trees`), the rows of a mesh (`geometry`), making the flat
picture of a tree, choosing when a flat tree becomes a real one, and what reads the shadow maps.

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

**The shadow of tree crowns** falls on bark too: for the old look only, and off unless the program asks for it. The two pictures, the sum and where they
are read stand in [ground/BEHAVIOUR.md](../ground/BEHAVIOUR.md#the-shadow-of-tree-crowns). The light and the shine of the sun get less, the shine after it is held
at 1, and the light of the sky and of the lamp do not. `[code]` It is read where the wind has put the bark. `[point]` In the old game some draws of a trunk take the place before
the wind; here all of it takes the true one. `[own]` Leaves, flat branches with leaves, and trees that are one flat picture do not have it: a crown does not shade itself. `[code]`

## Trees that are one flat picture

An upright rectangle with a picture of the whole tree: no bumps, no shine, no lamp, no wind. `[counted]` There are two kinds.
A **far tree** is one of up to 228 in a draw, 13,000 to 98,000 units away in the recordings. A **tree card** is drawn alone,
near enough to become a real tree soon, and the program turns it.

- **Light:** the sky's, and the sun's by its height alone, as on level ground: straight above all of it, at 30 degrees half, below
  the ground none. The side it comes from does not count. `[measured]` A far tree shows the part of the sun that its brightness
  says, which was 0.91 for all that were recorded `[counted]`; a card always shows 0.85. `[measured]` For a card "up" is what its
  corners give as their facing.
- **Where a far tree stands:** upright on its foot, and square to the way the camera looks, taken level. So all trees of a picture
  stand parallel, also those at its side. The first number of a corner goes to the right as the camera sees it, the third up,
  both times the size of the tree. A camera that looks straight down gives no broken numbers. `[own]`
- **Where it ends:** by the distance from the eye to its foot. The game says where trees begin to go and over how many units; 96 % of
  the way a tree is still whole, and then it is gone at once. `[measured]` A soft end, by holes that grow, is allowed. `[own]`
- **Holes:** a pixel of a far tree counts when the alpha of the picture is above 0.45; of a card above its cut-off, 84 when it is
  wholly there and 255 when it is gone. `[measured]` `[counted]` The program works that out with the rules of `trees`.
- **How sharp the picture is read** is a setting of the player, one for each kind, and it can change from one frame to the next. It is
  added to the size of the picture that a card picks by itself, in steps of half: -0.75 for far trees and -0.25 for tree cards as the
  game comes, so both are read a little sharper. 0 is good where a card cannot shift. It holds for these pictures only. `[measured]`
- **The picture** stops at its edge and does not repeat. Both sides are drawn, and depth is tested and written. `[counted]`
- **Fog** as below. By depth alone, trees on hills at the side of the picture would be off by up to 17 %. `[worked out]` In rain cards are
  fog and nothing else, and still drawn.

These trees look as they did and not better: Septim's own far trees will take the
place of the first kind for who wants that. `[own]`

## Fog

None up to the near distance, all at the far one, an even rise in between, over the finished colour. The distance of a point is
its depth, counted longer toward the edge: times the root of 1 + x² + y², where x and y are 1 at the sides of the picture. It
must be the fog of everything around the tree. `[measured]`

## What a program can hang in `[own]`

| | Leaves | Trunks | Tree cards |
|---|---|---|---|
| The sun's shadow | takes the sun's share, and the light through the leaves wholly | takes the sun's share and the shine | takes the sun's share |
| The sky's light by direction | - | in place of the plain one | in place of the plain one |
| The lamp's shadow | - | takes the lamp's share | - |

Far trees take none of these.

So sky, sun and lamp stay apart until the end of the pixel half. What a program needs around that `[code]`:

- **A call before everything else,** also before a leaf throws a pixel away: a shadow works out its place from how things change to the pixels
  beside it, and after a hole that cannot be trusted.
- **How much a shadow could take,** along with the question. Reading a shadow is dear, and there is no need where no sun arrives.
- **At the end of a trunk or a flat tree** how much of the light was sun, without shine and before the colour of the picture. What darkens corners later wants to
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
- The colour picture repeats, but for flat trees, and is read smoothly, also between its levels, with up to 8 samples on edge. `[code]`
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

| Flat trees, as a part of the middle brightness | From 500 pixels | Smaller |
|---|---:|---:|
| Covered pixels that differ | 6 % | 10 % |
| The colour of the whole | 2 % | 3 % |
| Blocks of 8 x 8 pixels, on average | 3 % | 5 % |
| Single pixels, on average | 8 % | 8 % |
| Corners | 0.01 pixel | 0.01 pixel |

In single points of flat trees a corner lands within 0.1 unit, and shown or not shown is always right.

Single points of light: 2 % of the brightest light in the point. Of the 80 of trunks, four may be further off, where the shine
ends.
