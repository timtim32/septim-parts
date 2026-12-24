# Water

Makes the waves of water, and the rings of rain and of who wades, anew on the graphics card for every picture. The surface that reads them comes later.
No dependencies, no global state, no threads; the C++ side does not talk to a graphics card, and its header can be read by C++14.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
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

For who wades there is `Wader`, one for each, with a sheet and a `StepTime(WADING_STEPS)` of their own: it gives the line that they press, for `WadingStep`, and
how many dots the sheet has to move. Both belong to the first step of a picture alone.
When no step is due, keep the sheet, and do not call it: then nothing gets lost.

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
- **The sheet of who wades moves by whole dots.** Then the rings stay sharp, however slowly somebody walks. Its middle is `Wader::Middle`, up to 4 units away
  from the person.

## Checked

On an Apple M5 Pro, through MoltenVK. `water_card_tests` holds the waves, the rings and full rain against the tables of [BEHAVIOUR.md](BEHAVIOUR.md), and
`tools/compare_waves.py` lets the `compare.py` of the describing side judge them against what the card made in the running game:

| Share of what is allowed | At once | After 600 s | After 3600 s |
|---|---:|---:|---:|
| Day | 0.55 | 0.59 | 0.60 |
| Caves | 0.41 | 0.58 | 0.44 |
| Lava | 0.51 | 0.52 | 0.53 |
| Full rain on the sea, 266 drops a second, 5 seconds after it began | RAINA | | |
| The recorded rain, 1200 drops a second | RAINB | | |

Of twelve sets of chance numbers seven pass in every wind; set 12 is the best.

| Time on the card, microseconds | |
|---|---:|
| Waves of 128 dots, both passes | 54 |
| Waves of 256 dots | 105 |
| One step of rain with 7 drops, and its picture | RAINT |

- One drop gives the numbers of all four tables.
- **Not checked:** in the game, on another real card, the swamp, and how the rings of who wades look. With the numbers of the description they lean far more than in the one
  recording; see [QUESTIONS.md](QUESTIONS.md).
