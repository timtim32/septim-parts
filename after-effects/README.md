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
| Smaller | `smaller.frag`; with `-DBRIGHT` it gives the bright part too, as its second colour | the picture | `Where`; `BrightPartNumbers` |
| Average | `average.frag` | this picture made small, the average of last time | `AverageNumbers` |
| Brightness | `brightness.frag`; with `-DGLOW` it adds the glow of the game | the picture, the average, the glow | `BrightnessNumbers` |
| Bright part | `bright_part.frag`; with `-DOLDER` for the older glow | the small picture | `BrightPartNumbers`, `OlderBrightPartNumbers` |
| Blur, one way | `blur.frag` | what must be blurred | `Blur` |
| Older glow | `older_glow.frag` | the picture, the glow | `Where` |
| Hit | `hit.frag` | the picture, the blurred one | `HitNumbers` |
| Behind menus | `menu.frag` | the picture | `MenuNumbers` |
| Local map | `local_map.frag` | the place from above, the picture for the lines, paper | `Where` |

The pictures stand in descriptor set 1. All are read smoothly and hold on to their edge. `smaller.frag` and `average.frag`
with `-DINTO=1` draw into the second picture of a pass, so that they can go along in the pass of another step.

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

// Brightness: the picture to 256, to 16; then the average.
AverageNumbers average;
average.left = first ? 0 : AverageLeft(eye, seconds);
average.size = SMALLEST; // It reads the picture of 16 by 16.
average.longest = longest; // Of the weather that the game has now. Left alone it is 1.
BrightnessNumbers brightness{Where(width, height), eye.upTo};

// The glow of the game: the bright part of the small picture, across, down.
BrightPartNumbers part;
part.where = small;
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

- **Draw in as few passes as you can;** see below.
- **A step that is off is a draw that is not there.** Leave out its small picture and its blur too.
- **The average needs two pictures of one pixel,** of half floats or more: read the one, write the other, and change
  them with each picture. With `left` 0 the old one is not read, so it may hold anything the first time.
- **The small picture is made once** for all that need it, but each step wants that of the picture that goes into it.
- **The pictures before step 2 hold floats.** After it eight bits a colour are enough. The bright part and its blur hold
  floats too: for the glow of the game they go above 1.
- **The older bright part reads the alpha of the picture,** so making it smaller keeps the alpha.
- **A glow of your own** in place of that of the game: take `brightness.frag` without `-DGLOW`.

## Few passes

What these steps calculate costs next to nothing. **A pass costs, whatever is drawn in it:** on an M5 Pro 12 to 15
microseconds for each pass that needs the picture of the one before it. So the steps that run in every picture go into
four passes, and not into one for each step:

| Pass | First picture | Second picture |
|---|---|---|
| 1, 256 by 256 | `smaller.frag -DBRIGHT`: the small picture | the same draw: its bright part |
| 2, 256 by 256 | `blur.frag` across, of the bright part | `smaller.frag -DINTO=1`: the small picture to 16 by 16 |
| 3, 256 by 256 | `blur.frag` down | `average.frag -DINTO=1`: one pixel, out of those 16 by 16 |
| 4, the screen | `brightness.frag -DGLOW`, which reads the first pixel of the average | |

- **All pictures of a pass are equally large.** So the second pictures of passes 2 and 3 are 256 by 256 too, and only
  their first 16 by 16 pixels and their first pixel are drawn, with a viewport and a scissor of that size. The rest holds
  anything, and is never read.
- **Each draw in passes 2 and 3 writes one of the two pictures.** The write mask of the other is 0. Vulkan calls that
  `independentBlend`.
- **The second picture of pass 3 is the average that is kept,** so there are two of them, in turn.
- **Without the glow of the game** there are four passes too: to 256, to 16, the average, and `brightness.frag`.
- **Throw the old content of a picture away** at the start of its pass (`VK_ATTACHMENT_LOAD_OP_DONT_CARE`).
- **Let only the pixel half wait for the pass before.** `whole.vert` reads no picture. A barrier that makes the vertex half
  wait too costs 12 microseconds in this row.

`tools/AfterEffectsRow.cpp` draws both rows like this. As a test it checks that they give the same picture and the same
average, to the last bit on an M5 Pro.

A program that draws each step in a pass of its own, and the average out of one pixel, still gets the same picture. It only
has to be compiled again, because `AverageNumbers` has grown: by `size`, and later by `longest`. Give all of it to the shader;
what is not given may be anything.

What was tried and does not pay: three passes, with the blur across and down in one draw or with the small pictures made
straight from the large one (a pixel then has to read far too much); the average read in the vertex half; a blur that reads
eight at a time.

## Design

- **Making smaller is one draw,** that takes the mean of every pixel that goes in, with what lies half in it for a half.
  It reads four pixels at once, and eight times that side by side: in a loop of single readings the card waits for each.
  Nothing is left out, so thin bright things do not flicker.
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

**Time of the steps that run in every picture,** in microseconds at 1280 by 720, with the glow of the game. Before: each step
in a pass of its own, with the shaders as they were first. Measured with `after_effects_row time`, twenty pictures at once;
a pass is what the row takes longer with it than without it.

| Before | Time | Now | Time |
|---|---:|---|---:|
| to 256 | 27 | to 256, with the bright part | 9 |
| to 16 | 18 | across, and to 16 | 12 |
| to 1 | 9 | down, and the average | 7 |
| average | 2 | brightness | 24 |
| bright part | 13 | | |
| across | 8 | | |
| down | 9 | | |
| brightness | 27 | | |
| **together** | **113** | **together** | **52** |

| Whole row | Before | Now |
|---|---:|---:|
| 1280 by 720, with the glow of the game | 113 | 52 |
| without it | 66 | 48 |
| 2560 by 1440, with the glow of the game | 222 | 138 |
| without it | 165 | 112 |
| 1280 by 720, one picture in each 1/60 second, with the glow of the game | 445 | 215 |
| without it | 343 | 164 |

With one picture in each 1/60 second the card has little to do, and then it runs slower. In a game it also draws the world, so
the truth lies between the two. Other programs used the card at the same time; a second round gave the same within 5 % at 60
pictures a second, and up to 17 microseconds more for the row of now with twenty at once.

**Time of a step by itself,** for a picture of 2560 by 1440: only what the shader does, without the price of a pass.

| Step | Time |
|---|---:|
| Night sight | 11 |
| Brightness; with the glow of the game | 12; 15 |
| Bright part; its blur, across and down | less than 0.1; 2 x 0.5 |
| Older glow, adding | 12 |
| Hit | 17 |
| Behind menus | 9 |
| Local map, a piece of 256 by 256 | 0.2 |

`after_effects_case time` draws a step 20 times in one pass and takes the quickest of 15 passes, while other programs
use the card too. With the picture all of one colour, so a real one can be slower. The times of the rows too are for a
picture of one colour.

GitHub runs the made-up draws on Linux, on a graphics card in software.

**Not checked:** making the picture smaller, the average on whole pictures and the local map, against a recording: there
is none, so they rest on the points and on made-up pictures. The numbers of a vampire in the sun, over time. In the
game, on another real card, and the short row next to the old shaders for time.
