# Foliage

The shaders that draw the leaves and trunks of trees near the player and their shadows, and the woods far away, with numbers of
our own layout, and what a program needs to feed them. No dependencies, no global state, no threads; the C++ side does not talk to a graphics card,
and its header can be read by C++14.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

**A folder of its own, and not a piece of `shadows` or `trees`:** what these shaders share is the wind and the way a leaf turns,
and that must be the same in the picture and in the shadow. `shadows` knows nothing of the picture, and `trees` nothing of
shaders.

## The shaders

GLSL for Vulkan 1.0 and later, in [shaders](shaders). Compile them with `glslc`, or with `glslangValidator -V`. What other parts need as well
stands in [common/shaders](../common/shaders); they find it by themselves, as long as the folders of this repository stay together.

    glslc -I foliage/shaders foliage/shaders/leaves_shadow.vert -o leaves_shadow.vert.spv

| Shape | Vertex half | Pixel half | Reads |
|---|---|---|---|
| Leaves in the picture | `leaves.vert` | `leaves.frag` | place, picture place, leaf values, facing |
| Trunk and branches in the picture | `trunk.vert` | `trunk.frag` | place, picture place, bark values, facing, bark right and up |
| Leaves in a shadow map | `leaves_shadow.vert` | `leaves_shadow.frag` | place, picture place, leaf values |
| Trunk and branches in a shadow map | `trunk_shadow.vert` | none | place, bark values |
| Far trees, each one flat picture | `far_tree.vert` | `flat_tree.frag` with `-DFAR` | place, picture place, and for each tree a `FarTree` |
| A tree card: one tree as a flat picture | `tree_card.vert` | `flat_tree.frag` | place, picture place, facing |

- **The numbers of a draw are push constants,** 88 bytes, 80 for a shadow and 92 for flat trees; every card takes 128.
- **All else stands in one storage buffer** for the whole frame, that is bound once. A draw says at which row its own begin.
  So the wind of a tree is written once for its trunk, its leaves and all their shadows, and the corners once for a kind of
  tree.

| What | Bytes | Once for each |
|---|---:|---|
| `Wind` | 240 | tree and frame |
| `Card` | 32 | view: the picture, and each shadow map |
| `Corners` | 384 | kind of tree |
| `Light` | 48 | frame: one for leaves, one for trunks |
| `TreeLight` | 96 | tree and frame |
| `Woods` | 32 | picture, for all far trees |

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

// And for the picture:
SetFog(light, 4096, 150000);
numbers.light = rows.Put(light); // Once for all leaves.
SetLamp(tree, lampLight, lampPlace, reach);
numbers.tree = rows.Put(tree); // Once for a tree.
vkCmdPushConstants(commands, layout, VERTEX | FRAGMENT, 0, sizeof(numbers), &numbers);
```

The settings of a pipeline: depth test "less or equal", depth written, no bias, no stencil, both sides drawn. The viewport
begins half a pixel to the right and down with up being up, and the scissor is the rectangle itself, as `ViewportFor` of
`shadows` gives it.

In the picture the alpha is not written: leave it out of the colour mask. No mixing.

### Under trees

`trunk.frag` with `-DCROWNS` has the shadow of tree crowns of the old game; without that word it is byte for byte what it was. Leaves and flat trees do not have it.
The tree brings one row more, of 64 bytes, right behind its `TreeLight`:

```cpp
const TurnedCrowns crowns = septim::common::TurnedCrownsOf(toWorld, corner, 20480, sway, 512); // Corner and sway in the world.
numbers.tree = rows.Put(tree, &crowns);
```

Its two pictures are at `CROWN_MASK` and `CROWN_PATTERN` (10 and 11), as for `things`, and their samplers too: see "Under trees" in
[things/README.md](../things/README.md).

### Woods far away

```cpp
// Once, when that land is loaded: a vertex buffer that goes on by one for each tree ("instance rate").
FarTree tree{{x, y, z}, size, brightness};

// Once for a picture:
Woods woods{};
SetView(woods, eye, look);         // Where the camera looks, not the way to a tree.
SetEnd(woods, 100352, 12288);      // As the game gives it. A tree goes at once; a fourth number gives it a soft end.
FlatNumbers numbers{};             // Push constants, 92 bytes.
numbers.woods = rows.Put(woods);
numbers.light = rows.Put(light);   // With SetFog, as for all around it.
numbers.sizeShift = FAR_SIZE_SHIFT; // Or what the player has set.
numbers.cutOff = FAR_CUT_OFF;      // And toScreen and sunWay, both from the world.
vkCmdDrawIndexed(commands, 6, trees, 0, 0, 0);
```

A tree card is a draw of its own: `toScreen` and `sunWay` from its own space, and `CutOffFor` of a cut-off from 84, wholly there, to
255, gone. For both the sampler of the picture stops at the edge ("clamp to edge"), and has no bias of its own: that is `sizeShift`, a
number of each draw. It is a setting of the player, `CARD_SIZE_SHIFT` for a card as the game comes, and 0 is what a card does by itself.

### What a program can hang in

`openings.glsl` holds functions for what Septim adds itself: the shadow of the sun and of a lamp, and light of the sky by direction. Beside
those it calls `Begin` before everything else and, for trunks and flat trees, `End` after it. `End` gets the light of the sun and all light, how much of the
sun its shadow left, and how far away the pixel is; it has the same form as in `things`. By itself all this adds nothing. To add something,
write an `openings.glsl` of your own and name its folder first:

    glslc -I my/shaders -I foliage/shaders foliage/shaders/leaves.frag -o leaves.frag.spv

It may use set 1 from binding 2 on, which stays free but for 10 and 11 with `-DCROWNS`, the sets from 2 on, and more push constants behind the 88 bytes, or 92 for flat
trees. An output of its own, such as one for what `End` is given, goes to location 1 or later.

## Design

- **One draw for a trunk.** Light, shine and fog are in one shader; without a lamp or shine that piece is skipped.
- **A trunk's shadow has a shader of its own** and does not go through `solid.vert` of `shadows`: the branches of the shadow must
  bend with the leaves of the shadow.
- **A shadow is told what it can take.** `SunLeft` and `LampLeft` are given that light, so they can skip the reading where it is 0.
- **Light is worked out at the corners** of a leaf and spread over the card. The three kinds go to the pixel half as shares, one
  number each, so a shadow can still take its part there.

- **A far wood is one rectangle and a list of trees,** and what is the same for a whole tree is worked out at its corners: a pixel only
  reads the picture and takes the fog.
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

| Leaves in the picture, 12 cases, as parts of the middle brightness | At rest: allowed | Worst | Moving: allowed | Worst |
|---|---:|---:|---:|---:|
| Covered pixels that differ | 5 % | 0.3 % | 8 % of the area | 3.8 % |
| The colour of the whole | 2 % | 0.5 % | 4 % | 0.8 % |
| Blocks of 8 x 8 pixels | 3 % | 0.5 % | 10 % | 3.1 % |
| Single pixels | 10 % | 0.6 % | - | |
| Corners | 0.01 pixel | 0.0002 | - | |

The 80 single points of light for leaves, put through both halves on the card, are all right: the worst is 0.0 % off.

| Trunks in the picture, 6 cases, as parts of the middle brightness | Allowed | Worst |
|---|---:|---:|
| Covered pixels that differ | 5 % | 1.8 % |
| The colour of the whole | 6 % brighter, 2 % darker | 5.1 % brighter |
| Blocks of 8 x 8 pixels | 6 % | 3.8 % |
| Single pixels | 10 % | 6.4 % |
| How pixels differ from their block | 5.5 % | 5.4 % |
| Corners | 1 pixel | 0.0006 |

Of the 80 single points of light for trunks two are more than 2 % off, by 8.6 % at most. Both lie where the shine ends, which is
smooth here; four were allowed.

**Under trees:** the 12 places of trunks in `crown-shadow-more.json` are right, at most 0.00006 off in both pictures, where 0.0001 is allowed. No recorded draw has that
shadow yet, there are no points for its light on bark, and its time on the card is not measured. `common/tools/compare_crowns.py` compares them.

| Trees that are one flat picture, 13 cases, as parts of the middle brightness | Allowed | Worst |
|---|---:|---:|
| Covered pixels that differ | 6 %, small ones 10 % | 0.4 %, 2 of 87 pixels |
| The colour of the whole | 2 %, small ones 3 % | 0.1 % |
| Blocks of 8 x 8 pixels | 3 %, small ones 5 % | 0.1 % |
| Single pixels | 8 % | 0.2 % |
| Corners | 0.01 pixel | 0.004 |

That close only with the size shift of the game as it comes; without it single pixels of far trees are 5.5 % off. Of the 200 single points
all are right, also which trees are gone: the worst is 0.5 % off.

| Time on the card for one draw | Microseconds | Corners |
|---|---:|---:|
| Far trees, 9 cases with 3 to 228 trees | 0.2 to 5.4 | 12 to 912 |
| A tree card, 4 cases | about 1 at most | 4 |
| Leaves in a shadow map, 10 cases | 2.7 to 9.6 | 200 to 1,248 |
| Leaves in the picture, 12 cases | 3.7 to 13.9 | 968 to 2,620 |
| Trunks in the picture, 6 cases | 1.9 to 5.2 | 369 to 2,144 |

`foliage_case time` draws a case 200 times in one pass and takes the quickest of 15 passes, while other programs use the card too.
The slowest are trees that are small on the screen, probably because all copies fall on the same few pixels there.

GitHub runs the made-up draws on Linux, on a graphics card in software.

**Not checked:** the shadow of a trunk against a recording, as there is none (made-up bark is tested); recorded draws with a lamp and
fog, own light or shine at once; the soft end of far trees next to the hard one of the game, and a flat tree with a picture of a mod;
in the game, on another real card, and next to the old shaders for time.
