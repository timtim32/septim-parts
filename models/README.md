# Models

Reads the game's model and animation files (`.nif` and `.kf`): bytes in, plain data out. Nothing is drawn or played here;
later parts, such as animation and particles, build on it.

- [FORMAT.md](FORMAT.md): the file, what was found in the game's own files, and how sure it is.
- [QUESTIONS.md](QUESTIONS.md): what is open.

## Use

```cpp
#include "septim/models/Model.h"

using namespace septim::models;

std::string error;
std::unique_ptr<const Model> model = ReadModel(bytes.data(), bytes.size(), error);
if (!model)
    Log(error); // "block 12 (NiNode), byte 3456: the file ends too early"
else if (const Node* root = model->Get<Node>(model->roots[0]))
    for (LinkTo<Placed> child : root->children)
        if (const Shape* shape = model->Get<Shape>(child))
            Draw(model->Get(shape->data)); // a ShapeData, or null
```

The bytes are not needed after reading. Any number of threads can read files at the same time, and look at one model.

## Design

- **One struct for each content, not for each kind.** The file has some 200 kinds of blocks, many with the same contents.
  [Blocks.h](include/septim/models/Blocks.h) has the structs, [Kinds.h](include/septim/models/Kinds.h) says which kinds
  they stand for, and `Block::kind` tells the kinds apart.
- **A link is a number**, with the struct that belongs there in its type. `Model::Get` gives the block, or null if there is
  none or if it is something else. It also finds more general contents: `Get<Placed>` finds a node.
- **Arrays are ready to use:** aligned, in one piece, in the file's order. All strips of a shape are one list of points,
  all sets of texture places one list of pairs.
- **One pass and one piece of memory.** Arrays are copied whole into memory that the model owns. For 97 of 100 files of the
  game that is a single piece.
- **One description** of all blocks, [Fields.h](src/Fields.h), is used to read, to write back and to make files up for the
  tests. The game does not need writing, so it is not in the interface.
- **Nothing is thrown away.** A value without a known meaning is called `raw`. Written back, a file is the same, byte for
  byte; the only exception is a yes or no in files before 4.1.0.1, where any number but zero is a yes.

## Safe with any file

Every count is held against the rest of the file before anything is done with it. A model never takes more than 8 bytes
of memory for each byte of its file, plus one megabyte; the game's files need at most 3. A link always leads to a block that
exists. A block that contains itself is refused, so whoever goes through the children, the controllers or the shapes of a
model always comes to an end.

## Kinds that are not known

The game's files hold none. In a file of a mod they can, and the format does not say how long a block is. So the reader
looks for a place from which the rest of the file can be read to its last byte, with links to the right kinds and with
likely numbers. The block becomes an `UnknownBlock` with its bytes, everything else is as usual, and `Model::unknown` says
how many there are. If no place is found, the file is refused.

This is a guess. To see how good it is, a kind that the reader does know was hidden from it, for each kind in a sample of
the game's files: of 3848 tries 96 of 100 were right, 2 of 100 were refused, and in 2 of 100 a place was found that is a
few bytes off, mostly for kinds that differ in length and occur more than once. Whoever uses the model can treat a file
with `unknown` above zero with more care, for instance by reading it again without the part that is wrong. A typical file
takes 3 ms then; the worst was 2.2 seconds, for 5.8 MB.

## How fast

All 12,069 files of the game, 1527 MB once unpacked, on one thread of an Apple M5 Pro, with the bytes already in memory:

| | |
|---|---|
| a file, on average | 0.008 ms |
| a megabyte, on average | 0.06 ms |
| the slowest file, 5.8 MB | 0.6 ms |

A busy computer took up to four times as long. The tests print the same numbers for two made-up files.

## Try it

    build/models/model_info FILE               every block of a file, with its values
    build/models/model_info FOLDER [THREADS]   reads and writes back every file below a folder, and prints a summary

`tools/bsa.py` takes the files out of the game's archives, to a folder outside this repository.
