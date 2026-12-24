# Core: sight, camera, ray and box

Written by the builder in own words, after draft 2 of the describing side (24 December 2026). Where the two differ, that
draft counts. It leans on [BEHAVIOUR.md](BEHAVIOUR.md): points, matrices, placements, balls, planes and the six planes
of a view are there.

Marks: `[seen]` measured with the present functions as a closed box, `[code]` found in the present program by the
describing side, `[book]` general mathematics, `[own]` our choice. Without a mark: `[seen]`.

## How exact

- **The same bits:** the corners of a box. They say how high and wide a body is, and that reaches the physics and
  scripts. `[code]`
- **One in a million** of the largest number in or out: the camera. Directions are 0.000001 off at most, also far from
  the middle of the world.
- **Yes and no are the same,** except when a change of one in 100,000 in the input would turn the answer around. The
  describing side has a list of the measured cases where that is so.
- Nothing but the box gets into a save or a script. `[code]`

## In sight

- **A ball and the planes of a view:** wholly at the outer side of one plane is out of sight. A plane that has the ball
  wholly at its inner side goes off, for that ball and for all that is within it. Just touching a plane is wholly at
  that side. Only planes that are on take part; without any the answer is yes. A ball near a corner of the view may be
  called in sight while it is not, never the other way.
- This is asked for every thing in the scene, for every view, in every frame. `[code]`
- **Two views that share space,** each taken from the camera itself up to farthest. One within the other counts, and so
  do two that only cross. A wrong no makes light or a shadow vanish and a wrong yes only costs time, so when it is a
  matter of rounding the answer is yes.

## The camera

- **Nearest** becomes the largest of what was given, farthest divided by the largest ratio (10,000), and the least near
  (0.1). Both limits can be set.
- **Closing in on a ball:** farthest is the distance of its middle along the look direction plus the radius, and nearest
  that distance minus the radius, limited as above. When farthest would be 0 or less there is nothing to see.
- **Looking at a point:** no answer when the point is nearer than 0.00001, or when up has no length or lies along the
  look direction. Along is: a sine of 0.000001 or less. `[own]`
- **To the screen:** x from -1 at the left to 1 at the right, y from -1 at the bottom to 1 at the top, z from 0 at
  nearest to 1 at farthest, w the distance ahead. In a flat view the same with w 1. The present program gives something
  else for a flat view, and nobody asks it. `[code]` `[own]`
- **A ball on the screen:** a rectangle that holds everything of it that can be seen. The present one is a little too
  small for a ball that is near. Here it is exact: the lines through the camera that touch the ball. When a part of the
  ball is at or behind the camera it is the whole screen. `[own]`
- **A ray through the view:** x to the right and y up, in the units of the view. With perspective from the camera,
  through the point at distance 1; flat straight ahead, from beside the camera.
- **From a pixel** to that x and y: along the width from left to right, along the height from top to bottom. `[code]`

## A ray

It has a start and a direction, and no end. The direction need not have length 1; "along" counts in directions.

- **A ball:** a start in it or on it is a hit, whatever the direction. Otherwise the ray must go toward the middle, and
  come within the radius. Just touching counts.
- **A triangle:** its front is where the corners go round against the clock. Sides and corners count, and so does a
  start in the triangle itself. What lies behind the start does not. When the size of
  direction · ((b - a) × (c - a)) is below 0.00001 there is no hit: the ray goes along it, or it is too small.
- **No gaps:** a ray through the side that two triangles share hits at least one. `[own]`
- **Through a thing:** the ray goes into the space of the thing without getting length 1 there. "Along" is then the same
  in both. `[code]`

What a wrong answer costs: a thing that the player stands in is found with such rays. A wrong no can leave the player
stuck. `[code]`

## A box

Middle and half sizes, six floats, as in model files. Lowest corner = middle - half, highest = middle + half. A half
size can be below 0; then the two change places, and nothing repairs that.

## Not part of this

What tells whether two things bump into each other, trees of boxes, how large a ball is on the screen as one number, and
whether a ball comes into view while both move: nothing in the game asks for them. `[code]` The walk through the scene
is not part of this either.
