# Numbers

Keeps the numbers that shaders read, puts them in the registers of each shader, and says which bytes are new. No dependencies, no
graphics card, no global state.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

## Use

```cpp
#include "septim/numbers/Numbers.h"

using namespace septim::numbers;

// Once for each shader half: what it reads. Row 2 of this matrix is not read.
Shaders shaders;
std::string error;
const std::uint32_t half = shaders.Add(Stage::Vertex, {{"object to screen", 0, 2, 0}, {"object to screen", 3, 1, 3},
                                                       {"fog distances", 23, 1, 0}}, Packing::Close, error);
const std::uint32_t toScreen = shaders.Name(Stage::Vertex, "object to screen"); // Ask once and keep it.

// While drawing.
Numbers numbers(shaders);
numbers.Set(Stage::Vertex, toScreen, matrix, 4);
const Block block = numbers.Draw(half);
for (std::uint32_t i = 0; i < block.changes; ++i)
    Copy(block.data + block.changed[i].at, block.changed[i].bytes); // Or copy the whole block when there is a change.
```

- **Set a number when it changes, or always.** Setting the same bytes again costs a comparison and is no change. It does not matter
  whether a number belongs to a picture, a pass, a look or an object: the last value counts until there is another.
- **A block without changes** is the same as that of the draw before with the same half. The two can share one piece of memory
  on the card.
- **Packing:** `Close` puts the registers that are read behind each other; `PlaceOf` says where each one stands. `ByRegister` puts
  register r at byte 16 r, and leaves gaps.
- **A new buffer:** after `Forget` or `ForgetAll` everything counts as changed.
- **Registers without a name** get an empty name in the list. They hold what the last draw or `SetRegisters` put there.
- **The two halves have names of their own.** "Ambient light" of the vertex half and that of the pixel half are two numbers.
- **Threads:** a `Numbers` is for one thread. A copy of it goes on by itself, so a pass can be done on another thread.
  `Shaders` can be shared while nothing is added to it.

## Checked

- The recorded draws of the game, with `numbers_compare FOLDER`: 276 single draws and 600 in a row at four places. Every register
  holds the right bytes. In two of those draws, two registers were not compared, because the data does not name them.
- New bytes for each draw in those rows: 42 to 107 on average, over short rows of similar draws. That says nothing yet about a
  whole picture.
- Random draws against a plain model that writes every register, in the tests, also with the checks for memory and undefined
  behaviour.
- The time, with `numbers_time`, on an Apple M5 Pro with other work running: 5,000 made-up draws take 0.44 to 0.47 ms, so about
  90 ns a draw, when the game gives all numbers again for each draw. A quarter of those draws has 18 bones, and a quarter is leaves.
- Not checked: in the game, and with bad weather, at night, in a fight, in menus and in the planes of Oblivion.
