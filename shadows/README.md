# Shadows

The shaders that draw solid things, things with holes and bodies into the shadow maps of the sun and of lamps, with
numbers of our own layout, and what a program needs to feed them. No dependencies, no global state, no threads; the C++
side does not talk to a graphics card, and its header can be read by C++14.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

Leaves are in [foliage](../foliage), with the leaves of the picture: both must move together.

## The shaders

GLSL for Vulkan 1.0 and later, in [shaders](shaders). Compile them with `glslc`, or with `glslangValidator -V`. What other parts need as well
stands in [common/shaders](../common/shaders); they find it by themselves, as long as the folders of this repository stay together.

    glslc shadows/shaders/body_holes.vert -o body_holes.vert.spv

| Shape | Vertex half | Pixel half | Reads | Bytes of numbers |
|---|---|---|---|---|
| Solid | `solid.vert` | none | place | 64 |
| With holes | `holes.vert` | `holes.frag` | place, picture place | 68 |
| Body | `body.vert` | none | place, weights, bone numbers | 72, and 48 for each bone |
| Body with holes | `body_holes.vert` | `holes.frag` | all four | 72, and 48 for each bone |

- **The numbers are push constants**, 72 bytes at most; every card takes 128. One pipeline layout serves all shapes: a
  range of 72 bytes for both halves, set 0 with the bones and set 1 with the picture.
- **The rows of a mesh** stay as `geometry` makes them. Give each location of
  [Shadows.h](include/septim/shadows/Shadows.h) the offset that the layout of the mesh says; never a fixed one.
- **The bones of a whole frame** stand in one storage buffer that is bound once. A draw says at which row its own begin.

## Use

```cpp
#include "septim/shadows/Shadows.h"

using namespace septim::shadows;

BoneRows bones(memoryOfThisFrame, size); // Mapped memory of the card.
const std::uint32_t firstRow = bones.Put(rows, 18); // Once for each piece of a body; the same number in every map.
if (firstRow == NONE)
    ... // The buffer is too small: the caller must know, or the body has no shadow.

const Viewport viewport = ViewportFor(x, y, width, height); // With x, y, width, height as the scissor.

const CutOff cut = CutOffFor(Test::Above, 84);
if (cut.kept == Kept::Nothing)
    return; // Everything: draw it as a solid thing. Otherwise take the pipeline for TestNumber(cut.kept).

Numbers numbers;
std::memcpy(numbers.toScreen, toScreen, 64);
numbers.cutOff = cut.number;
numbers.firstBoneRow = firstRow;
vkCmdPushConstants(commands, layout, VERTEX | FRAGMENT, 0, BytesOf(Shape::BodyHoles), &numbers);
```

The settings of a pipeline: depth test "less or equal", depth written, no bias, no stencil, no colour, both sides drawn
(or as the player chose). Nearly every draw with holes has the test "above". For the others make `holes.frag` once more
with its constant 0 set to what `TestNumber` says: 1 the same, 2 below, 3 not the same.

## Design

- **No matrix is taken apart.** "To screen" comes ready from the game; places in the world are so large that single
  floats would lose the last bits.
- **One function for "to screen"** in all shapes, marked `precise` and `invariant`, so that a compiler does not work it out in two ways.
- **The sun needs only three rows,** 48 bytes. The fourth goes along all the same: then lamps use the same shaders.
- **Nothing is rounded in the shader.** An alpha counts as its nearest whole step, and the cut-off that the shader gets
  lies halfway between two of those: then a plain comparison says the same. `foliage` and `things` take that number from
  the same place, [Frame.h](../common/include/septim/common/Frame.h).
- **The half pixel is in the viewport.** The scissor keeps it inside the rectangle, so a kept picture beside it is not
  touched.

## Checked

On an Apple M5 Pro, through MoltenVK. `shadows_card_tests` draws made-up things, and `tools/compare_cases.py` draws the
14 recorded draws of the game that are not leaves and lets the `compare.py` of the describing side judge them:

| | Allowed | Worst of the 14 |
|---|---|---|
| Corners | 0.002 pixel, 0.000001 of depth | 0.0003 pixel, 0.00000014 |
| Pixels without holes, 13,067 in 10 draws | 1 in 200 | none missing, none extra |
| Their depth | 0.00003 | 0.0000008 |
| Pixels with holes, 1,471 in 4 draws | 1 in 10 | none missing, none extra, none with another depth |

The same corners, put through the slow calculation of `compare.py` instead of the card, are good too.

- Made up, because no recording has them: bodies with holes, every test with alphas at both sides of its border (0.4 and
  0.6 of a step from a whole one), a rectangle inside a larger picture, and a corner that must be equal to the last bit
  with and without holes.
- GitHub runs the made-up draws on Linux, on a graphics card in software.
- **Not checked:** in the game, on another real card, lamps with holes, and how much time it saves.
