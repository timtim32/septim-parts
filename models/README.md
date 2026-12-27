# Models

Reads the game's model and animation files (`.nif` and `.kf`): bytes in, plain data out. Nothing is drawn or played here;
later parts, such as animation and particles, build on it.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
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

What a renderer asks stands in [Looks.h](include/septim/models/Looks.h):

```cpp
for (const PlacedShape& s : ShapesOf(*model)) // Not what is hidden, for the editor, or for collision.
{
    const Text picture = s.look.Picture();    // "textures\\wood\\WoodPost01.dds"; BesideOf(picture, "_n") are its bumps.
    const Mixing mixing = MixingOf(s.look.alpha);
    Directions ways;                          // Where the picture goes on the surface, for the bumps.
    if (WaysOf(*model, s, ways))
        Draw(s.data->vertices, s.place, ways.right, ways.down, CornersOf(*s.data));
}
```

What stops things stands in [Solids.h](include/septim/models/Solids.h), as plain lists in the units of the model:

```cpp
for (const SolidBody& body : SolidsOf(*model, thing.size)) // The size is in the pieces already.
    for (const SolidPiece& piece : body.pieces)            // Boxes, capsules, balls, hulls and triangles.
        Add(thing.place * body.place, piece);
```

What hangs on what stands in [Nodes.h](include/septim/models/Nodes.h), as a plain list from the top down, and how a skin hangs on its bones in
[Skins.h](include/septim/models/Skins.h):

```cpp
const Tree tree = TreeOf(*model);
for (const TreeNode& node : tree.nodes)           // Its name, its place, what it hangs on, whether it is hidden.
    Add(node.name, node.above, node.place);
tree.NumberOf(shapes[0].shape);                   // Which node a shape is, or a body (`on`), or a mark.

Skin skin;
if (SkinOf(*model, *shape, skin, error))          // The names of the bones, and four weights for each corner.
    for (const Skin::Piece& piece : skin.pieces)
        Draw(piece.triangles, piece.weights, piece.boneOf);
```

What moves in a model, [moving-models](../moving-models) turns into animations that can be played.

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
- **Each block says where it stands** in the file: `from` and `size`, in bytes. So a game can take over one kind after
  another, and read the others from the same bytes in its own way.
- **Nothing is thrown away.** A value without a known meaning is called `raw`. Written back, a file is the same, byte for
  byte.
- **Old and new versions look the same.** Extra data that forms a chain is given as a list, the partition of a skin always
  stands with the skin, and turning keys go the short way round. All else is as in the file: BEHAVIOUR.md says what the game
  still has to do.

## Looks

- **A property counts for all that hangs under its node**, until one of the same kind comes nearer. In the game 746 of
  25,391 nodes have one, nearly always for depth. `[file]` That the nearest wins is our choice. `[own]`
- **`down` and not "up":** the first list of the tangents in a file goes to where the picture grows downward, and the
  green of the bump pictures counts that way too. See [FORMAT.md](FORMAT.md#pictures-and-the-way-they-lie).
- **Ways that are not in the file** are worked out from the corners: 3,666 of 35,330 shapes. Held against the lists of the
  other shapes, 88 of 100 corners come within 26 degrees in both ways. How the game works them out is not known here.
- **`PlacesOf` and not `FindPlaced`** for what a model can have several of: a bowl with three candles has three nodes `FlameNode0`. `[file]`
  `MarksOf` says whether the game hangs flames on them.
- Tried on the 8,026 files of the game's main archive that are read: every shape gives its triangles, and all but 382 their
  ways. Those have no normals or no places in a picture. `[file]`

## Solids

- **The fields of a piece are those that [bodies](../bodies) asks for,** under the same names, so handing them over is copying. A `Mat3` becomes
  its `Turn`, and the inertia goes over row by row. The two parts do not know each other.
- **One place for each body:** the pieces hang on the node, and the body stands where the node stands. What the file moves in between is in
  the pieces, in `middle` and in `inertia`.
- **Layers are given as they are.** What they mean the caller must know: 1 and 4 stop somebody who walks. `[own]`
- **Not here yet:** joints, and what a phantom's own matrix does. It is none in the three that were looked at. `block` leads to both.
- Tried on the 8,026 files: nothing is left out. See [FORMAT.md](FORMAT.md#what-stops-things). `[file]`

## Nodes and skins

- **One list for all:** the tree has the order in which `ShapesOf` and `SolidsOf` go, so a later node never stands above an earlier one.
- **A node that hangs in two places** is there twice. The game has two such models, with a camera under the root that is a root itself too. `[file]`
- **The pieces of a skin** are those of the file, with four weights for each corner. A skin without them becomes one piece, with the four
  largest weights of each corner. `[own]` All 1,619 skins of the game have them. `[file]`

## Safe with any file

Every count is held against the rest of the file before anything is done with it. A model never takes more than 8 bytes
of memory for each byte of its file, plus one megabyte; the game's files need at most 3. A link always leads to a block that
exists, and to a kind that belongs there. A block that contains itself is refused, so whoever goes through the children,
the controllers or the shapes of a model always comes to an end. A refused file gives a reason in words, with the block and
the byte. A file that can be used but is odd gives a `warning`.

## Kinds that are not known

The format does not say how long a block is, so a file with a kind that the reader does not know is refused, as in the game.
The message names the kind.

With `ReadSettings::guess` the reader tries further. It looks for a place from which the rest of the file can be read to its last byte, with links to the right kinds and with
likely numbers. The block becomes an `UnknownBlock` with its bytes, everything else is as usual, and `Model::unknown` says
how many there are. If no place is found, the file is refused.

This is a guess. To see how good it is, a kind that the reader does know was hidden from it, for each kind in a sample of
the game's files: of 3848 tries 96 of 100 were right, 2 of 100 were refused, and in 2 of 100 a place was found that is a
few bytes off, mostly for kinds that differ in length and occur more than once. Whoever uses the model can treat a file
with `unknown` above zero with more care, for instance by reading it again without the part that is wrong. A typical file
takes 3 ms then; the worst was 2.2 seconds, for 5.8 MB.

## How fast

The 12,063 files that the game accepts, 1527 MB once unpacked, on one thread of an Apple M5 Pro, with the bytes already in memory:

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
