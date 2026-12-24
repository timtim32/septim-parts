# Ground

The shaders that draw the ground and the hills far away, with numbers of our own layout, and what a program needs to feed them. No
dependencies, no global state, no threads; the C++ side is one header that does not talk to a graphics card and can be read by C++14.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

A piece of ground is **one draw**, where the game takes up to ten: all layers, sun, sky, lamps, glow, the far picture and fog.

## The shaders

GLSL for Vulkan 1.0 and later, in [shaders](shaders). Compile them with `glslc`, or with `glslangValidator -V`. They find `common/shaders` by
themselves, as long as the folders of this repository stay together.

    glslc -I ground/shaders -DLAYERS=5 ground/shaders/ground.frag -o ground.frag.spv

| Shape | Vertex half | Pixel half | Reads |
|---|---|---|---|
| A piece of ground | `ground.vert` | `ground.frag` | place, picture place, facing, right, up, corner colour, weights |
| Far ground | `hills.vert` | `hills.frag` | place, picture place |

| Word for the compiler | Gives |
|---|---|
| `-DLAYERS=n`, 1 to 9, the same for both halves | room for so many layers, with the lowest. A draw says which there are |
| `-DLAMPS=n`, 1 to 8, the same for both halves | room for so many lamps. A draw says how many there are |
| `-DGLOW`, pixel half of the ground | layers can have a glow picture |
| `-DFAR`, pixel half of the ground | the far picture comes over the piece. Only for the pieces that reach that far: see "Use" |
| `-DMIRROR`, pixel half of the far ground | the middle of the loaded square is left out. For the mirror of water |

- **The numbers of a draw are push constants,** 80 bytes. All else stands in one storage buffer for the whole frame, that is bound once.
- **One sampler serves all pictures** of a draw: a sampler at binding 0, and pictures without one at `ColourOf`, `BumpsOf` and `GlowOf` of
  [Ground.h](include/septim/ground/Ground.h). A piece can have 30 pictures, and some cards allow 16 samplers. It must be smooth, also
  between the sizes, repeat in both directions, and take up to 8 samples for a surface seen on edge.
- **A binding that a shader names must hold something.** Give a layer that a piece does not have, and a glow that it does not have, any
  picture, such as one of one dot; it is never read. With `-DLAYERS=3` the shader names those of three layers.
- **Rooms:** 1, 3, 5 and 9 layers with 0, 1, 4 and 8 lamps do for everything.

| What | Bytes | Once for each |
|---|---:|---|
| `Numbers` | 80 | draw |
| `Light` | 48 | place: the same for all things under one sky |
| `Piece` | 48, and 32 for each lamp | piece and frame |
| `Hills` | 48 | frame |

**The rows of a mesh** can be smaller than the 104 bytes of the game. The shader reads floats, and the card makes them out of anything: weights
of one byte (`R8G8B8A8_UNORM`), the ways and the colour of four bytes. That is 40 bytes for a corner. Bind no weights when a piece has one
layer, and only the first four up to five layers.

## Use

```cpp
#include "septim/ground/Ground.h"

using namespace septim::ground;

Rows rows(memoryOfThisFrame, size); // Mapped memory of the card.
SetFog(light, 4096, 150000);
numbers.light = rows.Put(light);

Piece piece{};
... // The sun, and with -DFAR the middle of the loaded square and the place in the far picture.
SetFar(piece, 8192, 10240);
lamps[0].perUnit = 1 / reach;
numbers.piece = rows.Put(piece, lamps, 2);
if (numbers.piece == NONE)
    ... // The buffer is too small: the caller must know, or the piece is not there.
numbers.has = FOG | HasLamps(2);
numbers.layers = HasLayer(0) | HasLayer(1) | HasLayer(4) | HasGlow(4);
vkCmdPushConstants(commands, layout, VERTEX | FRAGMENT, 0, sizeof(numbers), &numbers);
```

The settings of a pipeline: depth test "less or equal", nothing is mixed, the front is the side whose corners run against the clock, and backs
are left out. The alpha that comes out is 1.

- **A piece needs `-DFAR`** when any of its corners is farther than `begins` from the middle of the loaded square. The other pieces do without
  and look the same.
- **More than eight lamps on a piece:** give those that matter most. A piece is 2048 units wide, so sort them by what arrives there.
- **Draws that come on top** of the ground, such as blood, find it at the same spot to the last bit when they take their place from `ToScreen` in
  `common/shaders`. A test looks at that for all shaders of the ground.
- **Far ground first,** then clear the depth, then everything that is near, as the game does. A program that draws the hills last, behind a depth
  that says how far away they are, saves the pixels that the ground covers.
- **In the mirror of water** a piece has only its layers with sun and sky, and fog. Leave `HasLamps` and `HasGlow` out of its numbers and take the
  shader without `-DFAR`; its row can stay the same. The far ground gets `loweredBy` 0, `leftOut` 0.6 of the half width, and `-DMIRROR`.
- **Fog is off** without `FOG`, for a piece that lies nearer as a whole than where the fog begins.

### What a program can hang in

`openings.glsl` holds functions for what Septim adds itself: a shadow of the sun that may tint what is left, the shadow of each lamp, light of
the sky by direction, and more light, such as that of lava. They are asked **once for a pixel** and not for each layer, with the shape of the
ground. The answers go to every layer and to the far picture. Glow takes none of them. `End` gets the light of the sun and all light, how much of the
sun its shadow left, and how far away the pixel is; of several layers it gets the middle, by how much of each is seen. The far ground asks
the same functions, except that for lamps, with the shape that its bump picture has.

By itself all this adds nothing. To add something, write an `openings.glsl` of your own and name its folder first:

    glslc -I my/shaders -I ground/shaders ground/shaders/ground.frag -o ground.frag.spv

It may use the sets from 2 on, the bindings of set 1 from 31 on, and more push constants behind the 80 bytes. An output of its own goes to
location 1 or later. It differs from the one of `things` in one way: `SunLeft` gives a colour and not one number.

## Design

- **From the top layer down.** Each layer takes its part of what is still open, and what is covered by then is never read. The result is the
  same as from below to above. The far picture comes first of all, so beyond the end of the loaded ground no layer is read.
- **How the place in the pictures changes from pixel to pixel is worked out once,** before anything is skipped. Inside a branch a card does not know
  it, and would take a wrong size of the picture along the edge of a layer.
- **The way to the sun comes from the corners,** as with things. The ways to the lamps are worked out at each pixel, from right, up and
  facing. That costs two locations between the halves for any number of lamps, and a lamp close to the ground gives a round spot.
- **The far picture and the far ground come out of one function,** so they are the same where they meet.
- **The far ground faces as its bump picture says** for the openings. Its mesh has few corners and knows less.

## Where it differs from the game on purpose

**A layer covers the lamps and the glow of what lies below it.** In the game those of an upper layer come on top and nothing covers them. The
recorded points have it that way, so WHAT_DIFFERS

A test holds both numbers of the description beside each other: "a layer covers the lamps and the glow".
