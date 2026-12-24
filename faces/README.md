# Faces

Reads the four kinds of face files of the game and does the sums with them: the shape of a head, the picture that colours it, the
movements of lips and eyes, sliders, age and man or woman. It opens no files, has no dependencies, keeps no global state and starts
no threads.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do, and how the files are made up.
- [QUESTIONS.md](QUESTIONS.md): what is open.

## Use

Both headers can be read by a program in C++14.

```cpp
#include "septim/faces/Files.h"
#include "septim/faces/Sums.h"

using namespace septim::faces;

ShapeFile shape; // ColourFile, MovementFile and ControlFile go the same way.
std::string error;
if (!Read(bytes.data(), bytes.size(), shape, error))
    Log(error); // "the file ends too early"; `shape` is empty then

// When a person appears. The points of the model come first, then the extra points of the movement file.
std::vector<float> rest = moves.places;
MoveToShape(&shape, {evenShape, 50}, {unevenShape, 30}, rest.data(), rest.size() / 3);
MakeColours(&colour, {colours, 50}, 0, picture.data(), picture.size()); // red, green, blue, 127

// Every frame, for each movement that is not at rest.
std::copy_n(rest.begin(), moves.points * 3, points);
AddDifference(moves, aah, 0.4f, points, moves.points);
AddPosition(moves, blinkLeft, 1.0f, rest.data(), rest.size() / 3, points, moves.points);

// The face menu.
SetSlider(control.shape, slider, wanted, evenShape, 50);
SetTraits(control.shapeTraits, 40.0f, 0.0f, evenShape, 50); // Age and man/woman, always together.
```

- **What was read is on its own.** The bytes of the file may go. Any number of threads may look at it.
- **No shape file:** give `nullptr`, and the points stay as they are. A file that could not be read is not the same.
- **Not the same number of points:** hold `MovementFile::points` against the model, and do not use the file when they differ.
- **Names** are as they stand in the file. The game does not look at capitals.
- **Only the first 30 colour directions are kept,** which is all that the game asks for. `even` is still the number in the file. For more,
  give `Read` another number.
- **No sum asks for memory,** and none throws.

## Design

- **A size in a file is held against the length of the file first.** So a file of 200 bytes that speaks of 4,000,000,000 points costs
  nothing.
- **Points are moved in floats, direction after direction, in the order of the file.** Every number goes through the same steps wherever
  it stands, and the compiler may not join two of them. So equal points of a head and an ear stay equal. The points go in pieces that
  stay near the processor while all directions pass over them.
- **The picture is made in whole numbers only.** The way of BEHAVIOUR.md goes through numbers with a point, but gives the same as moving 16
  bits and holding to the limits.
- **Sliders, age and man/woman** are worked out in 64 bits and rounded at the end.
- **No code for one kind of processor.** The loops are plain, and the compiler makes them wide.

## Checked

- All 321 made-up cases of the describing side: what is read and the pictures are the same, the other numbers within what is
  allowed.
- The 261 face files of the game, on an Apple M5 Pro, with one made-up person: what is read and the 20 pictures are the same to the
  byte. The moved points that were measured, a few of each of the 154 shape files, do not differ. Sliders and age differ by at most 0.22 of
  what is allowed.
- Damage: every place where a small file can be cut, nonsense for each size and for two together, and 5.7 million files with bytes
  changed by chance, with the checks for addresses and undefined behaviour on. Also 40 damaged ones of each file of the game. Always a yes
  that can be used or a no, and never much more memory than the file is long. The tests do a smaller number of these each time.

**Time,** on one thread of an Apple M5 Pro, the shortest of 15 tries, with the bytes of the file in memory. "Before" is the present
program, as the describing side measured it on the same kind of computer; the two were not run side by side.

| What | Files | Middle, before | Now | Slowest, before | Now |
|---|---|---|---|---|---|
| Read a shape file | 154 | 0.33 ms | 0.013 ms | 1.4 ms | 0.05 ms |
| Read a colour file | 20 | 0.03 ms | 0.03 ms | 0.4 ms | 0.12 ms |
| Read a movement file | 86 | 0.01 ms | 0.0005 ms | 0.3 ms | 0.011 ms |
| Read the control file | 1 | 0.03 ms | 0.002 ms | | |
| Move the points of one part to a shape | 154 | 0.05 ms | 0.014 ms | 0.2 ms | 0.06 ms |
| Colour picture, 32 x 32 | 12 | 0.03 ms | 0.004 ms | | |
| Colour picture, 256 x 256 | 8 | | 0.32 ms | 1.5 ms | 0.38 ms |
| One difference move | 77 | | 0.26 µs | | 0.52 µs |
| One position move | 9 | | 0.13 µs | | 0.20 µs |

Not checked: in the game, and the time on another processor.

`faces_compare FOLDER GAME.JSON` does all this with the files of the game, unpacked with `tools/bsa.py`, and the measurements of the
describing side. Both stay outside this repository.
