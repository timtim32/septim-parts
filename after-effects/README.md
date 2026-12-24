# After-effects

The steps that the game lays over the finished picture: the shaders, what a program needs to feed them, and what moves
on from one picture to the next. No dependencies, no global state, no threads; the C++ side does not talk to a graphics
card and can be read by C++14.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

## The shaders

GLSL for Vulkan 1.0 and later, in [shaders](shaders). Every step is `whole.vert`, one triangle over the whole picture
without a mesh, and a pixel half:

    glslc after-effects/shaders/hit.frag -o hit.frag.spv

| Step | Pixel half | Reads, from binding 0 on | Push constants |
|---|---|---|---|
| Night sight | `night_sight.frag` | the picture | `Where` |
| Smaller | `smaller.frag` | the picture | `Where` |
| Average | `average.frag` | this picture as one pixel, the average of last time | `AverageNumbers` |
| Brightness | `brightness.frag`; with `-DGLOW` it adds the glow of the game | the picture, the average, the glow | `BrightnessNumbers` |
| Bright part | `bright_part.frag`; with `-DOLDER` for the older glow | the small picture | `BrightPartNumbers`, `OlderBrightPartNumbers` |
| Blur, one way | `blur.frag` | what must be blurred | `Blur` |
| Older glow | `older_glow.frag` | the picture, the glow | `Where` |
| Hit | `hit.frag` | the picture, the blurred one | `HitNumbers` |
| Behind menus | `menu.frag` | the picture | `MenuNumbers` |
| Local map | `local_map.frag` | the place from above, the picture for the lines, paper | `Where` |

The pictures stand in descriptor set 1. All are read smoothly and hold on to their edge.

**Steps together in one draw.** What each step does to a colour is a small function in
[functions.glsl](shaders/functions.glsl), without pictures or numbers of a draw. Night sight and brightness, for
example, can go in one draw:

```glsl
#include "functions.glsl"
vec3 seen = min(NightSight(texture(picture, at).rgb), 1.0);
seen = min(seen * DarkerBy(average, upTo), 1.0);
```

Mind the cuts at 1: the functions leave them to you. And the average then has to be that of the picture **after** night
sight.

## Use

```cpp
#include "septim/after_effects/AfterEffects.h"

using namespace septim::after_effects;

const Eye& eye = inside ? INSIDE : OUTSIDE;
Where small(SMALL, SMALL); // Of what is drawn, not of what is read.

// Brightness: the picture to 256, to 16, to 1; then the average.
AverageNumbers average;
average.left = first ? 0 : AverageLeft(eye, seconds);
BrightnessNumbers brightness{Where(width, height), eye.upTo};

// The glow of the game: the bright part of the small picture, across, down.
SetBrightPart(part, eye);
Blur blur;
SetGlow(blur, eye);
blur.where = small;
... blur.Across() ... blur.Down()

// A hit.
hit.Take(BY_WEAPON);
hit.Pass(seconds); // With each picture.
if (hit.On())      // Small picture, SetHitBlur, across, down, and then:
    SetHit(numbers, hit, turned);
```

- **A step that is off is a draw that is not there.** Leave out its small picture and its blur too.
- **The average needs two pictures of one pixel,** of half floats or more: read the one, write the other, and change
  them with each picture. With `left` 0 the old one is not read, so it may hold anything the first time.
- **The small picture is made once** for all that need it, but each step wants that of the picture that goes into it.
- **The pictures before step 2 hold floats.** After it eight bits a colour are enough. The bright part and its blur hold
  floats too: for the glow of the game they go above 1.
- **The older bright part reads the alpha of the picture,** so making it smaller keeps the alpha.
- **A glow of your own** in place of that of the game: take `brightness.frag` without `-DGLOW`.

## Design

- **Making smaller is one draw,** that takes the mean of every pixel that goes in, with what lies half in it for a half.
  It reads four pixels at once. Nothing is left out, so thin bright things do not flicker.
- **The two rounds of the glow outside are one round here,** with weights that do the same. So it is two draws and not
  four.
- **All blurs are one shader.** What is different is in the numbers.
- **The average never keeps what is no number.** One broken pixel somewhere in the world would otherwise make the
  picture black until the game is started again.

## Checked

On an Apple M5 Pro, through MoltenVK. `after_effects_card_tests` draws made-up pictures. `tools/compare_cases.py` draws
the recorded steps of the game, puts the single points through the shaders on the card, and lets the `compare.py` of the
describing side judge them.

- **Single points:** all 272 are right, the furthest off a thirtieth of what is allowed.
- **Recorded steps:** all 15 are right. The middle colour is at most 0.16 % off (1 % is allowed), single pixels on
  average at most 0.47 % (2 % is allowed).

The recordings were made a little beside the right spot, as the old game reads. The tool moves its reading by the same
for these cases; the shaders read at the right spot.

Time on the card, in microseconds, for a picture of 2560 by 1440:

| Step | Time |
|---|---:|
| Night sight | 11 |
| Picture to 256, to 16, to 1, and the average | 4.1 + 1.8 + 0.6 + less than 0.1 |
| Brightness; with the glow of the game | 12; 15 |
| Bright part; its blur, across and down | less than 0.1; 2 x 0.5 |
| Older glow, adding | 12 |
| Hit | 17 |
| Behind menus | 9 |
| Local map, a piece of 256 by 256 | 0.2 |

`after_effects_case time` draws a step 20 times in one pass and takes the quickest of 15 passes, while other programs
use the card too. A pass of its own for each step, as in a game, costs a little more. With the picture all of one
colour, so a real one can be slower.

GitHub runs the made-up draws on Linux, on a graphics card in software.

**Not checked:** making the picture smaller, the average on whole pictures and the local map, against a recording: there
is none, so they rest on the points and on made-up pictures. The numbers of a vampire in the sun, over time. In the
game, on another real card, and next to the old shaders for time.
