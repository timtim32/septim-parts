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

## Wind

In this order, for every point of a tree `[code]`:

1. Septim's own wind, from the place of the point. For a leaf that is the middle of its card, and the whole card moves along.
2. The matrix of the wind group, as far as the share says.

The other order looks as good, but then everywhere: trunk, leaves and both shadows.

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
