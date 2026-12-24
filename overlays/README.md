# Overlays

The shaders for what lies over a thing or stands for one, with numbers of our own layout, and what a program needs to
feed them. No dependencies, no global state, no threads; the C++ side is one header that does not talk to a graphics
card and can be read by C++14.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

Small things (flames, sparks, smoke, dust, halos, beams of light), glow, mirror, blood, and what bends the picture
behind it.

It uses [things](../things): a glow, a mirror, blood on a wall and what bends are a thing drawn once more, with the
vertex halves from there or, for the glow, one that is made of the same functions.

## The shaders

GLSL for Vulkan 1.0 and later, in [shaders](shaders). They find `common/shaders` by themselves, as long as the folders
of this repository stay together.

    glslc -I overlays/shaders overlays/shaders/small.frag -o small.frag.spv

| What | Vertex half | Pixel half | Pictures |
|---|---|---|---|
| Small thing | `small.vert` | `small.frag`; with `-DHOLES` for a cut-off | `PICTURE` |
| Glow | `glow.vert`; with `-DBODY` for a body | `glow.frag` | `BUMPS`, `OVER`: the pattern, or one white dot |
| Mirror | of things, `-DFINE` | `mirror.frag` | `BUMPS`, `OVER`: a cube |
| Blood on a wall | `thing.vert` of things, `-DFINE` | `stains.frag`; with `-DHOLES` for a thing with holes | `OVER`: the four stains; with holes `PICTURE` |
| Blood on a body | `blood.vert` | `blood.frag` | `OVER`: the four stains |
| Bending, how far | of things, `-DFINE` | `bend.frag`; with `-DAIR` for heat and waves | `BUMPS` |
| Bending, the picture | `bent.vert` | `bent.frag` | `PICTURE`: the finished picture, `SHIFTS` |

`glow.vert` goes through the same functions as those of things. "Of things" is `thing.vert` or `body.vert` in
[things/shaders](../things/shaders), compiled without `-DLAMPS`.

| What | Bytes | Once for each |
|---|---:|---|
| `SmallNumbers`, push constants | 80 | draw |
| `BloodNumbers`, push constants | 76 | draw of blood on a body |
| `ThingNumbers`, push constants: those of `things` | 84 | draw of all others |
| `Small`, in the rows of the frame | 64 | thing that is lit or has its picture turned; others need none |
| `Glow`, `Mirror`, in the rows of the frame | 64 | thing |
| `Stain`, in the rows of the frame | 64 | stain, at most 8 for a draw |
| `Bending`, in the rows of the frame | 48 | thing |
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

### Over a thing that was drawn

Take the push constants of the thing itself, with the same bones, and only change the row and what it has:

```cpp
ThingNumbers numbers = ofTheThing;
numbers.thing = rows.Put(glow);
numbers.has = things::FOG; // Glow: the fog, when there is any. No lamps.

numbers.thing = rows.Put(mirror);
numbers.has = things::CORNER_COLOURS; // Mirror: when the thing has them.

numbers.thing = rows.Put(stains, 3);
numbers.has = HasStains(3); // Blood on a wall.
```

- **Depth test "less or equal", and write no depth.** The corners are the same to the last bit, so only the nearest
  surface gets it. Leave out backs as the thing itself does.
- **How they are laid.** Adds is source alpha and one. Mixes is source alpha and one minus source alpha. Brightest is
  the maximum of the two, `VK_BLEND_OP_MAX`. Darkens, for blood, is destination colour and one minus source alpha. A
  mirror is one and one.
- **The picture has to hold floats,** as a glow may give a colour below 0. After laying it a pixel can be a little below
  0 too: hold it at 0 where the light becomes what is seen.
- **Keep `patternMoved` and `bumpsMoved` between 0 and 1.** They only repeat, and after hours of adding up the pattern
  would move in steps.
- **The picture of the stains does not repeat,** and the others do.

### What bends the picture

1. When the picture is finished but for what the player holds, clear a second picture of the same size to 0. Use
   `VK_FORMAT_R16G16B16A16_SFLOAT`: eight bits are too coarse.
2. Draw what bends into it with `bend.frag`, mixed by the alpha; the alpha itself as one and one minus source alpha.
   Test it against the depth of the picture. First the things, that write depth, so give them a copy of it, or draw
   their depth alone first. Then the air, that writes none.
3. Draw three corners with `bent.vert` and `bent.frag` into another picture than the one that is read. Where nothing
   bends, the picture comes out as it is, so a scissor around what bends is enough when the rest is there already.
4. Draw what the player holds.

`Bending::right` and `up` are the right and up of the screen as seen from the thing. For a thing that is scaled make
them as long as its scale.

### What a program can hang in

`openings.glsl` holds `SmallThing`, called last of all. It gets the colour and alpha that came out and how far away the
pixel is, and gives back what goes to the picture. By itself it changes nothing. It is the place for the soft edge of a
puff at a wall, and it may leave a pixel out. To use it, write an `openings.glsl` of your own and name its folder first:

    glslc -I my/shaders -I overlays/shaders overlays/shaders/small.frag -o small.frag.spv

It may use set 1 from binding 1 on, the sets from 2 on, and more push constants behind the 80 bytes.

## Design

- **One pair of shaders, and numbers that say what a thing has.** The light is worked out at the corners, so the pixel
  half is one reading and one product, whatever the thing is.
- **The sleeve of a glow is worked out at each pixel,** not at the corners as in the game. So it has no seam where it
  closes. How fast the place in the picture moves is worked out by hand there, or a line of the smallest size would
  show.
- **The way to the eye of a glow is worked out at the corners,** unlike that of a mirror. Corners that look away flip
  it, and in a triangle between front and back that makes the bright edge on cloaks that the game has. At each pixel a
  recorded body was up to 7.6 % off in its blocks, and now 2 %.
- **All stains of a wall are one draw,** and a stain that has nothing left at a pixel costs no reading of its picture.
- **What bends, and the picture that is bent, are two steps,** as each pixel must know whether the other place bends
  too.
- **Small things have their own vertex half** and not that of `things`: they lie over nothing that was drawn before, so
  their corners need not match another draw.

## Checked

On an Apple M5 Pro, through MoltenVK. `overlays_card_tests` draws made-up things. `tools/compare_cases.py` draws the
recorded draws of the game, puts the single points through both halves on the card, and lets the `compare.py` of the
describing side judge them. The draws of small things are judged twice: as the card drew them, and worked out slowly by
`compare.py` from what the vertex half gives.

All 359 single points are right. The furthest off is a third of what is allowed: the place in the pattern of a glow.

| Recorded draw | Pixels | Middle colour off | Blocks | Single pixels | Time on the card, microseconds |
|---|---:|---:|---:|---:|---:|
| Flames | 372 | 1.2 % | 1.2 % | 1.4 % | 1.0 |
| Smoke | 197 | 3.9 % | 4.0 % | 4.4 % | 1.5 |
| Puff in the sun | 175 | 0.6 % | 0.6 % | 0.8 % | 1.1 |
| Halo | 15,900 | 0.2 % | 0.2 % | 0.3 % | 0.8 |
| Half solid | 184 | 1.3 % | 1.4 % | 9.1 % | 0.3 |
| Glow that adds | 198 | 3.4 % | 3.4 % | 3.6 % | 0.6 |
| Glow that mixes | 184 | 0.9 % | 0.9 % | 1.8 % | 0.7 |
| Glow, the brightest counts | 197 | 0.6 % | 0.7 % | 1.1 % | 0.8 |
| Mirror, a jar | 1,923 | 0.2 % | 0.3 % | 1.4 % | 1.2 |
| Mirror, armour | 3,044 | 0.0 % | 1.6 % | 6.7 % | 4.4 |
| Blood on a body | 49 | 0.9 % | 0.0 % | 1.3 % | 0.5 |
| Blood on the ground | 6,450 | 0.5 % | 0.1 % | 0.0 % | 94 |

Covered pixels are the same but for the two of blood, 4.1 % of 49 and 1.3 % of 6,450. Corners are at most 0.006 pixel
off. The smoke is very dark; worked out slowly it is 4.0 % off as well. The single pixels of half solid and of armour
lie in a fine picture seen from far away, where cards choose differently between its sizes.

`overlays_case time` draws a case 200 times in one pass and takes the quickest of 15 passes, while other programs use
the card too.

GitHub runs the made-up draws on Linux, on a graphics card in software.

The time of a glow or a mirror is that of the thing drawn once more, without the thing itself. The blood on the ground
takes long because that piece of ground covers at least nine tenths of the screen, and each pixel of it looks at four
stains.

**Not checked:** bending, against a recording (its points are right, and made-up ones are tested); a glow in thick fog;
blood turned by a quarter or more, but for its points; a small thing that covers, and one with a cut-off, against a
recording (made-up ones are tested); lightning and the sparks of spells, which were not recorded; in the game, on
another real card, and next to the old shaders for time.
