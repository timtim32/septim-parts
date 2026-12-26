# After-effects: what the part must do

Written by the builder in own words, after the description of the describing side (24 December 2026). Where that page
differs from this one, it counts.

Marks: `[code]` found in the present program by the describing side, `[card]` compared with colours that the graphics
card made, `[point]` measured on single points by the describing side, `[own]` our choice.

## In short, and in this order

The world is drawn. Then a few steps each make a new picture out of the whole picture. A step that is not on is left
out. The menus come on top later.

| | Step | When |
|---|---|---|
| 1 | Night sight | a spell for seeing in the dark works |
| 2 | Brightness, and the glow of the game | always; the glow only for who picks the look of the original |
| 3 | Older glow | the player picks "Bloom" in place of "HDR" |
| 4 | Bending | such a thing is in view. That is in [overlays](../overlays) |
| 5 | Blur when hit | a short while after a hit |

Apart from this row: **brown behind menus,** and the **local map,** once for each piece of it.

- The colours that go in are light, and may be far above 1. After night sight and after step 2 they are cut at 1, each
  by itself. **Always,** also where the old game forgets it. `[own]`
- Reading beside a picture gives the colour of its edge.
- The old game reads a little beside the right spot in some steps. Read at the right spot. `[own]`
- **The small picture** is the picture made smaller to 256 by 256, whatever the shape of the screen, by the mean of all
  pixels that go into one.

Not its work: what Septim adds itself, such as smooth edges, its own glow, other tone curves, dark corners and grain.

## Night sight `[point]` `[card]`

Red, green and blue are added up, and the sum lies on the tint (0.21, 0.5, 0.78). Cut at 1, before step 2. It is on or
off, without fading.

## Brightness `[point]` `[card]`

The eye gets used to the light. It makes a picture darker, never brighter.

- **The average** is the mean of the small picture. The first one counts at once. Then of the way to the new one this is
  left after 1/15 second: outside 0.7, inside 0.5; so it goes by time, not by the number of pictures. A picture that
  took longer counts as 1/15 second. `[code]`
- It is held as an arrow: never longer than a number that the game gives, never shorter than 0.01. What is longer keeps
  its direction, so its colour. The held one is kept. In a menu that stops the time it stands still.
- **How long it may be** is a number of the weather. `[file]` When the game gives nothing, or 0 or less, it is 1. While the
  weather changes it may lie anywhere between two of these, and a mod may give another one, from 0.1 to 10.

  | Where | The number |
  |---|---:|
  | Clear weather, the most common one, and the clear weathers of the Isles | 1.1 |
  | Storms of Oblivion, and storms around the gates | 1.2 |
  | The sky of one quest | 1.3 |
  | All other weathers, and where no number is given | 1 |

- **The picture** is multiplied by: a limit / the sum of the average, and never by more than 1. The limit is 1.2 outside
  and 1.0 inside. Inside is every place of its own behind a door.

## Glow of the game `[point]` `[card]`

| | Outside | Inside |
|---|---:|---:|
| Bright part: what lies above | 0.35 | 0.225 |
| times | 1.5 | 2.25 |
| One bell reaches, in pixels of the small picture | 4 | 7 |
| and is done | twice | once |

- The blur is a bell across and then down, that has 0.135 of its middle left where it ends. All of the light stays.
- Half of it is added, divided by the sum of the average or by the limit of the brightness, whichever is more. Never
  less than nothing.
- For a vampire in the sun a number rises from 1 to 2, by 1 in a second, and goes back as fast. It divides the first row
  and multiplies the second. `[code]`
- A larger small picture gets a spot of the same width on the screen. `[own]`

## Older glow `[point]` `[card]`

- **Bright part:** brightness is 0.6 red, 0.73 green and 0.8 blue together, at most 1. The colour is multiplied by the
  square of half of that, and 0.2 times the alpha. The number of the vampire goes to 3 here, and multiplies the half and
  the 0.2.
- **Blur:** nine points across, then nine down, evenly over 0.06 of the picture; they weigh 0.3 in the middle and 0.15,
  0.075, 0.05, 0.025 to each side. **Together 0.9, not 1.** That must stay.
- All of it is added to the picture.

## Blur when hit `[point]` `[card]`

Two numbers drive it. `[code]`

| | Shift | Blur |
|---|---:|---:|
| Hit by a weapon | 0.005 | 1.0 |
| Blocked | 0.001 | 0.3 |
| Pain with a blur of its own | 0.0075 | 1.05 |
| Explosion, right here | 0.025 | 1.4 |
| Explosion 5000 units away; between them a straight line, further nothing | 0.0005 | 0.91 |

- A new hit: the larger shift counts, and the new blur. They go down by 0.02 and by 0.5 in a second. In a menu they
  stand still, and when a talk begins they are gone.
- **Seen double:** the mean of the picture read at the shift further and as far back, as a share of the picture. The way
  is 0 for down and 90 for right, and turns round once in an hour of the game's day.
- **Blurred:** the small picture, blurred as the older glow but over 0.02 of the picture. So it is 0.81 as bright, and
  the edges of the screen get darker. That is how a hit feels.
- The blurred one is seen for half the blur times the distance to the middle, at most 1. That distance is 1 at the
  middle of each side, whatever the shape of the screen.

## Brown behind menus `[point]` `[card]`

At share 1 only the brightness is left, 0.299 red, 0.587 green and 0.114 blue, with (0.22, 0.136, -0.05) on top. At
share 0 it is the picture. Between them an even mix.

## Local map `[point]`

- **Ground:** a quarter of the place from above and three quarters of paper.
- **Lines:** brown (0.459, 0.231, 0.129), at most half solid, where the picture for the lines jumps. The change across
  and down over the eight pixels around, where the four straight beside count double; squared and added; red and green
  count for 0.2, blue for 0.15, alpha for 10 but at most 0.1.

## Good enough `[own]`

| | At most off |
|---|---:|
| A colour of a point; above 1 as a share | 0.01 |
| The average of a point | 0.005 |
| Middle colour of a case, each colour | 1 % |
| Single pixels of a case, on average | 2 % |
