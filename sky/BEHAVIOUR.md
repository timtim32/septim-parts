# Sky and rain: what the part must do

Written by the builder in own words, after the first version of the describing side (24 December 2026). Where that page
differs from this one, it counts.

Marks: `[code]` found in the present program by the describing side, `[counted]` counted in recordings of the running
game, `[card]` seen in pictures that the graphics card made, `[point]` known numbers in, colour out, measured by the
describing side, `[own]` our choice.

## In short

The part holds the shaders for the dome, clouds, sun, moons, stars, glare, rain, snow and mist, and what a program needs
to feed them. Nothing here is lit, and no fog lies over it: everything is a colour or a picture, times a few numbers.

Not its work: where the sun and the moons stand, the colours of the hour and the weather, how many drops fall and when,
and how large the glare is. The game works those out and hands them over as numbers. `[code]`

## The order `[counted]`

| | What | Laid | Notes |
|---|---|---|---|
| 1 | Dome | mixes | the ground is the colour of the fog, and shows through the lowest rim |
| 2 | Stars | adds | only when they show |
| 3 | Sun | adds | |
| 4 | Moons | mixes, then adds | first a disc in the colour of the upper sky, which hides stars behind the dark part; not by day |
| 5 | Clouds, the lower and the upper layer | mixes | |
| | *the world, water, things you can see through* | | |
| 6 | Rain, snow, mist | mixes | tested against the depth of the world, both sides drawn |
| 7 | Glare | adds | without a depth test |

- **Adds**: colour times alpha on top of what is there. **Mixes**: the same, and what is there loses as much as the
  alpha says.
- Nothing here writes depth, or the alpha of the picture. `[card]`
- **All of 1 to 5 stands at exactly the far end**, whatever its corners say, and is tested with "as near or nearer".
  Later steps know the sky by that depth. `[own]`
- **Colours above 1 stay above 1** in the sky: the sun is what makes the glow around bright things later.
- Only the largest size of a picture is read, smoothly. `[card]`

## Dome

- Red, green and blue of a corner say how much to take of three colours: near the horizon, the lower sky, the upper sky.
  They are added up, not averaged, and scaled by the brightness of the weather. `[point]`
- The alpha of the corner counts: without it a line stands at the horizon.

## Pictures

- Colour: picture x tint x brightness. Alpha: picture x solid x the alpha of the corner. Tint and brightness leave the
  alpha alone. `[point]`
- **Clouds that change:** both pictures are read at the same place, and red, green, blue and alpha each go in a straight
  line from the first to the second. The colour is not weighted by the alpha. `[point]`
- **Brightness while the weather changes:** that of the clouds runs along, that of the dome and the moons stays the old
  one and jumps at the end. The part draws with the number that comes. `[counted]`
- **Clouds that move:** a number is added to the second part of the picture place; the picture repeats. `[card]`
- **Stars** take no brightness. They fade near the horizon: nothing at height 0 above the eye, all from 7 units on, a
  straight line between. It is worked out at the corners. `[card]`
- **Clouds from under water** fade in the same way from another height. `[point]`

## Rain, snow and mist

- One mesh of small flat shapes; all corners of a shape carry the same start. A drop is at start + the way moved, in a
  box around the eye; what leaves on one side comes in on the other. `[point]`
- **All of it walks along with the eye.** The box moves with the eye and does not turn with the head. Nothing of the
  player's way is taken off what the drops have moved, so only their own speed moves them as seen from the eye. The same
  for snow and mist. `[code]`
- **Where the speed in a direction is exactly 0** the old way turns the place round in the middle of the box. Nobody
  sees that. The shader does not do it; a program can ask for it to put two pictures beside each other. `[point]`
  `[own]`
- **How it stands:** a corner is (right, towards the eye, up). Rain stands upright and turns only round its own axis.
  Snow and mist face the eye, with the "up" of the view. `[counted]`
- **Snow turns** in its own plane, by the time plus the across-part of its start, in radians; right goes to down. Shapes
  that do not turn take no angle from their start either. `[point]`
- **How much is left of the alpha:** (1 - d) x (1 - d), where d is the distance from the middle of the box, measured in
  boxes. The same for the whole shape. `[point]`
- **Colour:** the picture plus the light of the sky, held at 1. `[point]`

## What a program can add `[own]`

A factor on the alpha of rain, snow and mist in their pixel half, such as to fade close to a wall. It adds nothing by
itself.

## Good enough `[own]`

Everything as a share of the brightest of red, green, blue and "hides", at least 0.06.

| | Sky | Stars | Rain, snow, mist |
|---|---:|---:|---:|
| Pixels covered or not | 1 % | 1 % | 5 % |
| Middle colour | 1 % | 3 % | 3 % |
| Blocks of 8 by 8 pixels, on average | 1.5 % | 1.5 % | 8 % |
| Single pixels, on average | 3 % | 5 % | not judged |
| Corners, in pixels | 0.02 | 0.02 | 0.2 |

Single points: 0.004 for colour and alpha, 0.01 unit for the place of a drop.
