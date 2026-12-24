# Overlays

The shaders for what lies over a thing or stands for one, with numbers of our own layout, and what a program needs to
feed them. No dependencies, no global state, no threads; the C++ side is one header that does not talk to a graphics
card and can be read by C++14.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

Built now: small things, which are flames, sparks, smoke, dust, halos and beams of light. Mirror, glow, blood and
bending follow.

## The shaders

GLSL for Vulkan 1.0 and later, in [shaders](shaders). They find `common/shaders` by themselves, as long as the folders
of this repository stay together.

    glslc -I overlays/shaders overlays/shaders/small.frag -o small.frag.spv

`small.vert` and `small.frag` draw every small thing. Compile the pixel half a second time with `-DHOLES` for draws with
a cut-off.

| What | Bytes | Once for each |
|---|---:|---|
| `SmallNumbers`, push constants | 80 | draw |
| `Small`, in the rows of the frame | 64 | thing that is lit or has its picture turned; others need none |
| `Light`, in the rows of the frame | 48 | place: the same rows as for things |

- **The rows of a mesh** stay as they are. The locations are those of `things`. A location that does not count for a
  draw may point at anything in the row.
- **The corner colour of the game has blue first.** Say so in the format of that location (`VK_FORMAT_B8G8R8A8_UNORM`),
  and the card puts it right.

## Use

```cpp
#include "septim/overlays/Overlays.h"

using namespace septim::overlays;

SmallNumbers numbers; // As it is made: a white thing without light.
std::memcpy(numbers.toScreen, toScreen, 64);
numbers.has = CORNER_COLOURS; // Sparks and beams need no more.

// A puff in the sun:
Small small;
std::memcpy(small.ownColour, ownColour, 12);
std::memcpy(small.sunWay, sunWay, 12); // As seen from the thing.
numbers.small = rows.Put(small);
numbers.light = lightOfThings; // The row that Put gave for the Light of the place.
numbers.has |= LIT;
```

- **A flame** is lit but has no light: leave `light` at `NONE`, and only its own colour is left. Do the same when the
  mesh has no facing.
- **How it is laid:** adds is source alpha and one; adds all is one and one; mixes is source alpha and one minus source
  alpha. The shader gives the colour not yet scaled by the alpha.
- **Depth test "less or equal".** Most write no depth: what the draw says.

### What a program can hang in

`openings.glsl` holds `SmallThing`, called last of all. It gets the colour and alpha that came out and how far away the
pixel is, and gives back what goes to the picture. By itself it changes nothing. It is the place for the soft edge of a
puff at a wall, and it may leave a pixel out. To use it, write an `openings.glsl` of your own and name its folder first:

    glslc -I my/shaders -I overlays/shaders overlays/shaders/small.frag -o small.frag.spv

It may use set 1 from binding 1 on, the sets from 2 on, and more push constants behind the 80 bytes.

## Design

- **One pair of shaders, and numbers that say what a thing has.** The light is worked out at the corners, so the pixel
  half is one reading and one product, whatever the thing is.
- **Small things have their own vertex half** and not that of `things`: they lie over nothing that was drawn before, so
  their corners need not match another draw.

## Checked

On an Apple M5 Pro, through MoltenVK. `overlays_card_tests` draws made-up things. `tools/compare_cases.py` draws the
recorded draws of the game, puts the single points through both halves on the card, and lets the `compare.py` of the
describing side judge them. Each draw is judged twice: as the card drew it, and worked out slowly by `compare.py` from
what the vertex half gives.

All 45 single points of small things are right, with nothing worth naming between them.

| Recorded draw | Pixels | Middle colour off | Blocks | Single pixels | Time on the card, microseconds |
|---|---:|---:|---:|---:|---:|
| Flames | 372 | 1.2 % | 1.2 % | 1.4 % | 1.3 |
| Smoke | 197 | 3.9 % | 4.0 % | 4.4 % | 1.5 |
| Puff in the sun | 175 | 0.6 % | 0.6 % | 0.8 % | 1.2 |
| Halo | 15,900 | 0.2 % | 0.2 % | 0.3 % | 0.7 |
| Half solid | 184 | 1.3 % | 1.4 % | 9.1 % | 0.3 |

Covered pixels are the same everywhere, and corners at most 0.0008 pixel off. The smoke is very dark; worked out slowly
it is 4.0 % off as well. The single pixels of the last one lie in a fine picture seen from far away, where cards choose
differently between its sizes.

`overlays_case time` draws a case 200 times in one pass and takes the quickest of 15 passes, while other programs use
the card too.

GitHub runs the made-up draws on Linux, on a graphics card in software.

**Not checked:** a small thing that covers, and one with a cut-off, against a recording (made-up ones are tested);
lightning and the sparks of spells, which were not recorded; in the game, on another real card, and next to the old
shaders for time.
