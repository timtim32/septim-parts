# Water

Makes the waves of water, and the rings of rain and of who wades, anew on the graphics card for every picture, and draws the surface that
reads them, of water and of lava.
No dependencies, no global state, no threads; the C++ side does not talk to a graphics card, and its header can be read by C++14.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the waves and rings must do, and [SURFACE.md](SURFACE.md): what the surface must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

## The shaders

GLSL for Vulkan 1.0 and later, in [shaders](shaders). Compile them with `glslc`, or with `glslangValidator -V`. Every pass is one triangle of
[sheet.vert](shaders/sheet.vert) over a whole picture: `vkCmdDraw(commands, 3, 1, 0, 0)`, without corners, depth or mixing.

| Pass | Draws into | Reads |
|---|---|---|
| `waves_across.frag` | 128 (or 256) x 65, two floats of 32 bits | the rows of `WaveRows` |
| `waves.frag` | 128 x 128 (or 256 x 256), a colour | that picture |
| `rings_step.frag` | 256 x 256, two floats of 16 or 32 bits | the last sheet, and rows of `Press` |
| `rings.frag` | 256 x 256, a colour | the sheet, and the picture of waves (smoothed, repeating) |

- For who wades compile the last two with `-DWADING`; `rings.frag` then reads no waves.
- `-DGREEN_DOWN` for `waves.frag` and `rings.frag` turns green round, as in the pictures of the old game. Take it for all of them or for none: rain is
  mixed with the picture of waves.
- A colour is 8 bits for each of red, green and blue, or more. The dots of the two sheets are fetched, so they need no smoothing.
- The rows stand in the storage buffer of set 0, one for the whole frame; the pictures are the bindings of set 1; the numbers are push constants, 36 bytes at most.
- A step reads one sheet and draws the other: keep two of them, and change them round after each step.

## Use

```cpp
#include "septim/water/Water.h"

using namespace septim::water;

// When the wind changes. The rows stay in the buffer.
WaveRows({5, 100, 0.15f}, rowsOfTheCard);

// For each picture.
waveTime.Go(seconds, 0.7f);
const Across across{firstRow, 128, waveTime.Now()};
...                                                    // waves_across.frag, then waves.frag

for (std::uint32_t i = rainSteps.Go(seconds); i > 0; --i)
{
    Press drops[MOST_DROPS_IN_STEP];
    const std::uint32_t count = rain.Step(howHard * FULL_RAIN, drops);
    const Step step = RainStep(kind, putInTheBuffer(drops, count), count);
    ...                                                // rings_step.frag
}
```

For who wades there is `Wader`, one for each, with a sheet and a `StepTime(WADING_STEPS)` of their own. It gives the strip that they press, and how far the sheet has to
move, in dots and parts of them:

```cpp
for (std::uint32_t left = wadingSteps.Go(seconds); left > 0; --left)
{
    Press line;
    float moved[2];
    const bool goes = wader.Go(x, y, line, moved, left); // Each step takes its part of the way.
    Step step = WadingStep(kind, goes ? putInTheBuffer(&line, 1) : 0, goes);
    step.moved[0] = moved[0];
    step.moved[1] = moved[1];
    ...                                                  // rings_step.frag with -DWADING
}
```

When no step is due, keep the sheet, and do not call it: then nothing gets lost. The middle of the sheet is `Wader::Middle`, the place at the last step.

## The surface

What it must do stands in [SURFACE.md](SURFACE.md). `surface.vert` serves every sheet; `surface.frag` is compiled once for each kind:

    glslc -I water/shaders -DSHORE water/shaders/surface.frag -o shore.frag.spv

| Word for the compiler, one at most | Gives |
|---|---|
| none | water outside, seen from above, with a mirror picture |
| `-DFAR` | the water at the horizon: flat, without waves |
| `-DCAVE` | the mirror is a cube, and there is no sun |
| `-DNO_MIRROR` | no mirror picture: something made up stands in |
| `-DUNDER` | seen from below, everywhere |
| `-DLAVA` | lava, near and far. Where it is flat, give a wave picture of one dot: 0.5, 0.5, 1 |

| And with it | Gives |
|---|---|
| `-DSHORE` | reads the depth picture |
| `-DWADES` | a round patch around somebody who wades |
| `-DOWN` | a picture that lies on the water |
| `-DHOLES` | leaves out pixels with an alpha of 0, or outside `low` and `high`. `-DSHORE` and `-DWADES` have it always |

Without `-DHOLES` a card can leave out early what lies behind something else. Take it for a kind whose alpha can get to 0, or that is
drawn in two halves.

- **A corner brings along its place, and nothing else.** Where the pictures are read follows from the place in the world, so
  neighbouring sheets and patches read the same waves at the same spot.
- **The numbers of a sheet are push constants,** 96 bytes; every card takes 128.
- **The numbers of the kind of water stand in the rows,** 144 bytes, once in a frame for all sheets and patches of the same water. A program can put
  them in the same buffer as those of `things`.

| Binding in set 1 | Picture | At its edge |
|---|---|---|
| `MIRROR` | the world as seen from under the water, upside down: its first row is the bottom of the screen; with `-DCAVE` a cube | held |
| `WAVES` | how the water leans: what `waves.frag` made, or `rings.frag` when it rains | repeats |
| `OWN_PICTURE` | what lies on it | repeats |
| `DEPTH` | how deep it is | held |
| `RINGS` | the rings of one who wades, from `rings.frag` with `-DWADING` | held |

All are read smoothly, and only their largest size.

### Its use

```cpp
#include "septim/water/Surface.h"

using namespace septim::water;

Rows rows(memoryOfThisFrame, size); // Mapped memory of the card.
Surface surface{};
...                                   // The kind of water, already mixed for the time of day, and the sun.
surface.sunPower = sunIsSeen ? 15 : 0;
SetFog(surface, 4096, 170000);
SetWaves(surface, eye, movedBy);          // The eye in the world, as doubles.
SetDepth(surface, eye, pieceX, pieceY);   // With SHORE.
numbers.surface = rows.Put(surface);   // Once for all sheets.

numbers.fromEye[0] = static_cast<float>(sheet.x - eye[0]); // For each sheet.
```

**The order,** and what the pipelines need: depth test "less or equal", mixed by the alpha that comes out.

1. Far sheets, only from above.
2. Patches of who wades, only from above, `PATCH_ABOVE` the water, with corners at 512 to each side and its middle at `Wader::Middle`. They write a mark in the stencil.
   `RingSize` and `RingShare` give the two numbers for them.
3. Sheets near by, both sides, and only where there is no mark.

The front is the side whose corners run against the clock. From under water only the third are drawn, with `-DUNDER`.

**A sheet that can be less than half covered** (`-DSHORE`, or a kind with a least alpha below 0.5) is drawn twice: with `low` 0.5 and writing
depth, and then with `high` 0.5 and without. With `low` 0 and `high` 2 it is all of it in one draw. A mark must then be written in both.

### What a program hangs in

[openings.glsl](shaders/openings.glsl) has a function for each thing that Septim wants to do in its own way. Give the compiler a folder with
an `openings.glsl` of your own before `water/shaders`. What is off costs nothing: choose when the shader is made, and not per pixel.

| Function | For |
|---|---|
| `Begin` | how a number changes to the pixels beside this one, before any is thrown away |
| `WavesAt` | other waves; it calms them itself |
| `SunSpot`, `SunLeft` | another path of the sun, and a shadow on it |
| `ShoreLeft` | another edge at the shore |
| `FoamAt` | foam: a colour and how much it covers |
| `MirrorAt`, `CaveAt` | the only places where the mirror is read. The picture may still be changed up to just before the first draw |
| `LavaAt`, `LavaEnd` | the whole of lava before its fog, and the red after it |
| `End` | giving out how much the water mirrors, or a mark |

Pictures that an opening needs itself, such as the depth of the world behind the water, are for the program to add: bindings from 5 on.

### Its design

- **One vertex half and one pixel half** for what the game has a dozen of.
- **The place on the screen of the mirror is worked out from two numbers** that the vertex half hands on and the first two rows of `toScreen`: no more
  numbers than for flat water, and it stays exact far from the middle of the world.
- **No sun is a power of 0,** so there is no switch besides it.
- **`precise` and `invariant` places,** from [common/shaders](../common/shaders), as for all other things.

## Design

- **The sea after Phillips**, as in Jerry Tessendorf's *Simulating Ocean Water*. One number for the length and one for the height serve every wind; the
  chance numbers are a fixed set that passes in all three.
- **Two passes instead of one sum over all waves:** first all waves in x for each column, then all of them in y. That is 98 steps for a dot in place of 2,145, and
  no fast Fourier transform is needed.
- **Leaning comes from the heights of the neighbours**, as far away in a fine picture as in a coarse one, so that both show the same waves.
- **Rings lean by the sum of Sobel over the eight neighbours, times how strong they show**, and no further number. Both the worked-out rain and the recorded one
  fit with it.
- **Time comes as a part of a loop** of nine hours, worked out in doubles. Each wave runs a whole number of times in it, so nothing trembles after a long game and
  nothing jumps at its end.
- **The sheet of who wades moves by parts of a dot.** Each step mixes the four dots around, so older rings get softer. Whole dots kept them sharp, and then the arms
  behind a swimmer looked longer and sharper than in the game. Somebody whose way in a step is just a whole number of dots, both ways, still has sharp ones.

## Checked

On an Apple M5 Pro, through MoltenVK. `water_card_tests` holds the waves, the rings and full rain against the tables of [BEHAVIOUR.md](BEHAVIOUR.md), and
`tools/compare_waves.py` lets the `compare.py` of the describing side judge them against what the card made in the running game:

| Share of what is allowed | At once | After 600 s | After 3600 s |
|---|---:|---:|---:|
| Day | 0.43 | 0.33 | 0.38 |
| Caves | 0.43 | 0.71 | 0.54 |
| Lava | 0.34 | 0.32 | 0.34 |
| Full rain on the sea, 266 drops a second, 5 seconds after it began | 0.12 | | |
| The recorded rain, 1200 drops a second | 0.21 | | |

Those are for set 3729 of the chance numbers. The first choice, set 12, passes as well, but the describing side found its waves of 100 to 150 units 50 % too strong.

| Time on the card, microseconds | |
|---|---:|
| Waves of 128 dots, both passes | 54 |
| Waves of 256 dots | 105 |
| One step of rain with 7 drops, and its picture | 10 |
| One step of who wades | 7 |

- One drop gives the numbers of all four tables.
- **Not checked:** on another real card, and the swamp.

The rings of who wades were measured in the game, next to those of the old game. `[measured]` How much they lean, in degrees; "the steepest" is the mean of the steepest 3 of 100 dots:

| Swims, 133 units a second, dots away | 8 to 16 | 16 to 24 | 24 to 32 | 32 to 48 | 48 to 64 |
|---|---:|---:|---:|---:|---:|
| At a slant, steepest: old game | 50.6 | 32.6 | 15.1 | 4.3 | 1.5 |
| The part | 45.7 | 27.8 | 12.0 | 4.3 | 1.4 |
| Straight along the dots, steepest: old game | 63.5 | 52.3 | 22.2 | 8.1 | 2.6 |
| The part | 65.9 | 54.9 | 27.6 | 10.1 | 3.2 |

So a swimmer's trail is a little too soft at a slant, and about as much too strong straight along the dots. The mean, for everybody who goes slowly:

| The part divided by the old game, dots away | 0 to 8 | 8 to 16 | 16 to 32 |
|---|---:|---:|---:|
| Swims, 133 units a second, at a slant | 0.99 | 0.95 | 0.90 |
| Swims, 133, along the dots | 1.00 | 1.13 | 1.19 |
| Walks, 133, at a slant | 0.96 | 0.91 | 0.90 |
| Walks, 118, along the dots | 0.98 | 1.12 | 1.13 |
| Sneaks, 75, at a slant | 1.06 | 1.14 | 1.24 |
| Sneaks, 72, along the dots | 0.98 | 1.00 | 0.99 |
| 48, at a slant | 1.06 | 1.09 | 1.08 |
| 45, along the dots | 0.99 | 0.98 | 0.97 |

The 1.24 is 1.4 degrees in place of 1.2. At a slant is 35 degrees off the dots; other directions were not measured. Who runs, 284 to 374 units a second, is mostly within 10 %: measured before
the shortest strip got its length, but from 180 units a second on that changes nothing.

### The surface

`water_card_tests` draws made-up water and lava and looks up what comes out in the tables of the describing side. `tools/compare_surface.py` draws the recorded draws of the game
and lets the `compare.py` of the describing side judge them, each twice: as the card drew it, and worked out by hand from what the vertex half gives.

| On the card | Allowed | Worst |
|---|---:|---:|
| 480 single points: colour and alpha | 0.005 | 0.00005 |
| The same: where mirror and own picture are read | half a unit, or 1 % | 0.01 of that |
| 23 recorded draws: covered pixels that differ | 1 % | 0.0 % |
| Colour and alpha of the whole | 1 % | 0.1 % |
| Blocks of 8 x 8 pixels | 2 % | 0.1 % |
| Single pixels | 4 % | 0.1 % |
| Corners | 0.02 pixel | 0.0004 |

| Time on the card for one draw | Microseconds | Pixels |
|---|---:|---:|
| Water that fills most of the picture, with a shore (`day-steep`) | 29 | 873,505 |
| The same in a cave (`cave-steep`) | 21 | 921,600 |
| Far water (`day-far`) | 2.6 | 89,392 |
| A patch of who wades, close by (`wading-near`) | 29 to 44 | 740,565 |
| Lava (`lava-steep`) | 17 | 827,182 |
| From below (`under`) | 12 | 575,911 |

`surface_case time` draws a case many times in one pass, while other programs use the card too.

**Not checked:** in the game, on another real card, the mark of a patch, a draw in its two halves over a real world, and next to the old shaders for time. No recording has water
outside without a mirror, or somebody who wades in a cave or in rain; the first has single points, the others follow the same rules.
The swamp was not checked either. The one recording of who wades has old rings, about a second after somebody stopped; fresh ones were measured in the game, see above.
