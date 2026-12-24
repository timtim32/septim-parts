# Foliage

The shaders that draw the leaves and trunks of trees near the player, and their shadows, with numbers of our own layout, and
what a program needs to feed them. No dependencies, no global state, no threads; the C++ side does not talk to a graphics card,
and its header can be read by C++14.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

**A folder of its own, and not a piece of `shadows` or `trees`:** what these shaders share is the wind and the way a leaf turns,
and that must be the same in the picture and in the shadow. `shadows` knows nothing of the picture, and `trees` nothing of
shaders.

## The shaders

GLSL for Vulkan 1.0 and later, in [shaders](shaders). Compile them with `glslc`, or with `glslangValidator -V`:

    glslc -I foliage/shaders foliage/shaders/leaves_shadow.vert -o leaves_shadow.vert.spv

| Shape | Vertex half | Pixel half | Reads |
|---|---|---|---|
| Leaves in a shadow map | `leaves_shadow.vert` | `leaves_shadow.frag` | place, picture place, leaf values |

- **The numbers of a draw are push constants,** 80 bytes; every card takes 128.
- **All else stands in one storage buffer** for the whole frame, that is bound once. A draw says at which row its own begin.
  So the wind of a tree is written once for its trunk, its leaves and all their shadows, and the corners once for a kind of
  tree.

| What | Bytes | Once for each |
|---|---:|---|
| `Wind` | 240 | tree and frame |
| `Card` | 32 | view: the picture, and each shadow map |
| `Corners` | 384 | kind of tree |

- **The rows of a mesh** stay as `geometry` makes them. Give each location of
  [Foliage.h](include/septim/foliage/Foliage.h) the offset that the layout of the mesh says; never a fixed one.

## Use

```cpp
#include "septim/foliage/Foliage.h"

using namespace septim::foliage;

Rows rows(memoryOfThisFrame, size); // Mapped memory of the card.
Numbers numbers;
numbers.wind = rows.Put(wind);       // Once for a tree.
numbers.corners = rows.Put(corners); // Once for a kind of tree.
numbers.card = rows.Put(card);       // Once for a view.
if (numbers.wind == NONE)
    ... // The buffer is too small: the caller must know, or the tree is not there.
std::memcpy(numbers.toScreen, toScreen, 64);
numbers.cutOff = CutOffFor(84);
vkCmdPushConstants(commands, layout, VERTEX | FRAGMENT, 0, sizeof(numbers), &numbers);
```

The settings of a pipeline: depth test "less or equal", depth written, no bias, no stencil, both sides drawn. The viewport
begins half a pixel to the right and down with up being up, and the scissor is the rectangle itself, as `ViewportFor` of
`shadows` gives it.

## Design

- **The place of a card gives its phase.** So no number for it has to be stored, all four corners agree, and a leaf and its
  shadow swing as one.
- **Rock and rustle stand with the wind,** and not with the leaves: then a tree has one block of numbers for all that moves.
- **No matrix is taken apart.** "To screen" comes ready from the game.

## Checked

On an Apple M5 Pro, through MoltenVK. `foliage_card_tests` draws made-up trees, and `tools/compare_cases.py` draws the recorded
draws of the game and lets the `compare.py` of the describing side judge them. Each case is judged twice: as the card drew it, and
worked out slowly by `compare.py` from what the vertex half gives.

| Leaves in a shadow map, 10 cases | Allowed | Worst |
|---|---|---|
| Corners at rest | 0.002 pixel, 0.000001 of depth | 0.0001 pixel, 0.00000009 |
| Pixels at rest | 1 in 10, or 10 | 5 of 1,288; 10 of 85 |
| Corners that swing, beyond the largest swing | 0.5 unit | 0 |
| The middle of a card, on average | 0.05 unit | 0.001 |
| The size of the swing | 8 % | under 2 % |
| Swing of each card for itself | at least 45 % | 98 % |
| Covered area while it swings | 10 % | 4.7 %, 2 of 43 pixels |

GitHub runs the made-up draws on Linux, on a graphics card in software.

**Not checked:** in the game, on another real card, and next to the old shaders for time.
