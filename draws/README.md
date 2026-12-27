# Draws

Takes each draw as one complete order, checks it, numbers equal settings, and says what the graphics card must be told anew. No
dependencies, no graphics card, no global state.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

## Use

```cpp
#include "septim/draws/Draws.h"

using namespace septim::draws;

Draws draws; // Keep it: its numbers stay the same for good.

Pass world;
world.picture = 7; // Your own numbers, for pictures, shaders and meshes.
world.depthPicture = 8;
world.window = {0, 0, 1280, 720};
world.depth = Before::Clear;
if (draws.Begin(world))
    StartPass(world, ViewOf(world.window));

const Picture pictures[] = {{0, 31, 10, Reading()}, {2, 32, 1, Reading()}}; // Place, picture, its sizes, how to read it.
Order leaf;
leaf.vertexShader = 3;
leaf.pixelShader = 4;
leaf.reads = 1 << 0 | 1 << 2;
leaf.settings.cutsOut = true;
leaf.settings.drawn = Sides::Both;
leaf.cutOff = 128;
leaf.pictures = pictures;
leaf.pictureCount = 2;
leaf.mesh = {55, true, 300, 0, 0};

Told told;
std::string error;
if (draws.Add(leaf, told, error))
{
    if (told.anew & SETTINGS)
        Use(told.settings); // draws.AllSettings()[told.settings]
    ...
}
```

- **`ViewOf` does not turn the picture over.** Vulkan counts down the screen, and a matrix such as that of [core](../core), which [things](../things)
  uses, has up above 0. So give a viewport with a height below 0 there, as `ViewportFor` of [shadows](../shadows) does.
- **Settings are made plain.** Those that do the same have one number, and `AllSettings` holds them without what does not count. A
  mirrored object without its back is there as one without its front.
- **Moving depth:** `movesDepth` is a part of the range from 0 to 1, so that it does not hang on the kind of depth picture. A card that
  counts in smallest steps wants it times 2 to the number of bits.
- **`anew` and `newPictures`** are held to all that the card was told in this pass. When a place is not read by one draw and has the
  same picture again in the next, it is not told twice.
- **Strip or list, how many corners and where they start** go with each draw; `MESH` only says that it is another mesh. Where a card wants
  "strip or list" with its settings, make both kinds.
- **An order that is refused** counts as never given. The message says what is wrong.
- **Threads:** a `Draws` is for one thread. Two of them give numbers of their own.

## Checked

- The recorded draws of the game, with `draws_compare FOLDER`: 4,560 in nine places. The number of different looks, of different settings,
  and of changes is that of the description in each, with one difference: two pairs of the recorded sets differ only in how alpha
  mixes, while alpha is not written. They have one number here and two there. A pretend card that takes only what is called new holds every order, and in another
  order each draw gets the same.
- Random draws against a pretend card, in the tests.
- The time, with `draws_compare`, on an Apple M5 Pro: 30 ns a draw over those recorded draws.
- Not checked: in the game.
