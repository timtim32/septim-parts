# Sky

The shaders that draw the dome, clouds, sun, moons, stars, glare, rain, snow and mist, with numbers of our own layout,
and what a program needs to feed them. No dependencies, no global state, no threads; the C++ side does not talk to a
graphics card, and its header can be read by C++14.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

## The shaders

GLSL for Vulkan 1.0 and later, in [shaders](shaders). What other parts need as well stands in
[common/shaders](../common/shaders); they find it by themselves, as long as the folders of this repository stay
together.

    glslc -I sky/shaders sky/shaders/drops.frag -o drops.frag.spv

| Shape | Halves | Reads | Numbers |
|---|---|---|---|
| Dome | `dome.vert`, `dome.frag` | place, corner colour | `DomeNumbers`, 112 bytes |
| Clouds, sun, glare, moons, stars | `picture.vert`, `picture.frag` | place, picture place, corner colour | `PictureNumbers`, 104 bytes |
| Rain, snow, mist | `drops.vert`, `drops.frag` | place, picture place, start | `DropsNumbers`, 68 bytes, and `Drops`, 96 bytes in the rows of the frame |

- **The numbers of a draw are push constants;** every card takes 128 bytes. Only a layer of drops has more, so that
  stands in the storage buffer of the frame, as in `foliage` and `things`.
- **The rows of a mesh** stay as they are. Give each location of [Sky.h](include/septim/sky/Sky.h) the offset that the
  layout of the mesh says. *Start* may come from a second set of rows.

## Use

```cpp
#include "septim/sky/Sky.h"

using namespace septim::sky;

DomeNumbers dome;
std::memcpy(dome.toScreen, toScreen, 64);
SetColours(dome, nearHorizon, low, high, brightness);

PictureNumbers clouds; // As it is made: white, solid, no fade, no change.
std::memcpy(clouds.toScreen, toScreen, 64);
SetTint(clouds, tint, brightness);
clouds.second = shareOfTheNewWeather;
clouds.movesUpBy = moved;

PictureNumbers stars;
SetTint(stars, tint, 1);     // No brightness of the weather.
SetFade(stars, heightRow, 0); // From the horizon.
stars.solid = howMuchTheyShow;

for (int i = 0; i < 3; ++i)
    fallen[i] += speed[i] * secondsOfThisPicture; // Doubles that only grow.
Drops rain{};
SetBox(rain, low, high, fallen);
StandUpright(rain, eye); // Or FaceEye(snow, eye, up) and SetTurned(snow, turned).
std::memcpy(rain.skyLight, skyLight, 12);
numbers.drops = rows.Put(rain); // NONE: the buffer is too small.
```

- **Hand over only what the drops have fallen,** for the look of the game: there the rain walks along with the player.
  Take the way of the eye off `fallen` as well, and the rain stands in the world. That is another look, so it is a
  choice for who makes the game.
- **How each is laid** stands in [BEHAVIOUR.md](BEHAVIOUR.md). Adds: source alpha, one. Mixes: source alpha, one minus
  source alpha. The shaders give the colour not yet scaled by the alpha.
- **Depth test "less or equal"; no depth written;** the alpha of the picture is not written. The far end is depth 1.
- **The picture that is drawn on must hold light above 1** when the sky is drawn.
- **Without a change of clouds** `second` is 0 and the second picture is not read, but Vulkan still wants something
  there: bind the first one again.
- **Is the sun hidden?** For a draw that only counts, use `picture.vert` without a pixel half. Its depth may then be one
  step of a float before the far end, which "less or equal" does not mind.

### What a program can hang in

`openings.glsl` holds one function, `DropsLeft`: a factor on the alpha of rain, snow and mist. It hears that alpha and
how far away the drop is, and `gl_FragCoord` is there too. By itself it is 1. To change it, write an `openings.glsl` of
your own and name its folder first:

    glslc -I my/shaders -I sky/shaders sky/shaders/drops.frag -o drops.frag.spv

It may use set 1 from binding 1 on, the sets from 2 on, and more push constants behind the 68 bytes.

## Design

- **One pixel half for all pictures.** What a draw does not need is a number that does nothing: share 0, a fade that is
  1 everywhere. There are 3 to 12 of these draws in a picture, so more shaders would win nothing.
- **Brightness is not a number of its own.** It goes into the tint and the three colours before the draw.
- **The far end is made in both halves.** The vertex half gives w for the depth. But a card works out w / w as w x (1 /
  w), and on the Mac that was often 0.99999994. So the pixel half writes 1. It says that the depth only grows by that,
  so the card can still leave out what lies behind things.
- **How far drops have moved is a number of the program,** in doubles, and only the part within the box goes to the
  card. So rain falls as evenly after days as after a minute, and drops do not jump when the wind changes the speed.
- **The place of a drop is worked out in boxes,** from 0 to 1. The same number says how much of it is seen, and turning
  a direction round takes other numbers instead of a step in the shader.
- **How much of a drop is seen belongs to the drop,** so it goes `flat` to the pixel half.
- **The largest size is asked for in the shader** (`textureLod`), so no sampler can make clouds or stars dull.

## Checked

On an Apple M5 Pro, through MoltenVK. `sky_card_tests` draws a made-up sky and made-up drops. `tools/compare_cases.py`
draws the recorded draws of the game, puts the single points through both halves on the card, and lets the `compare.py`
of the describing side judge them.

All 300 single points are right. Colours of the dome, pictures and stars lie under 1 % of what is allowed off, places of
drops at most 79 % of it.

| Recorded draws, worst of each | Dome, clouds, sun, moons, glare: 29 | Allowed | Stars: 5 | Allowed | Rain, snow, mist: 6 | Allowed |
|---|---:|---:|---:|---:|---:|---:|
| Pixels covered or not | 0.0 % | 1 % | 0.0 % | 1 % | 0.0 % | 5 % |
| Middle colour | 0.4 % | 1 % | 1.9 % | 3 % | 2.5 % | 3 % |
| Blocks of 8 by 8 pixels | 0.4 % | 1.5 % | 0.4 % | 1.5 % | 2.5 % | 8 % |
| Single pixels | 0.7 % | 3 % | 2.7 % | 5 % | 2.9 % | not judged |
| Corners, in pixels | 0.0009 | 0.02 | 0.0006 | 0.02 | 0.16 | 0.2 |

The 2.5 % is mist, and only in how much it hides; its colours agree to 0.00001. `compare.py` finds the same when it
works the draw out slowly from the corners, so it comes from the recording, which has numbers of 16 bits. The other rain
and snow are at most 0.5 % off in their middle colour.

| Time on the card for one draw, 1280 x 720 | Microseconds |
|---|---:|
| Dome | 8 to 9 |
| Clouds; while they change | 6 to 11; 11 to 16 |
| Stars | 6 to 11 |
| Sun, glare | 6 to 11 |
| Moons | about 1 |
| Rain and snow, up to 34,130 corners | 2 to 6 |
| Mist | 35 |

`sky_case time` draws a case 50 times in one pass and takes the quickest of 15 passes, while other programs use the card
too.

GitHub runs the made-up draws on Linux, on a graphics card in software.

**Not checked:** clouds from under water against a recording (only single points); in the game, on another real card,
and next to the old shaders for time.
