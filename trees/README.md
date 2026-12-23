# Trees

Reads the game's tree files (`.spt`) and grows trees from them: trunk, branches and leaves in levels of detail, with
what the game needs to light them and to move them in the wind. The trees are those of the game, nearly to the last
leaf.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [FORMAT.md](FORMAT.md): the file. [MEASURED.md](MEASURED.md): what each value in it changes.
- [GROWING.md](GROWING.md): how a tree grows, what each rule rests on and how close it is.
- [QUESTIONS.md](QUESTIONS.md): what is open.

## Use

```cpp
#include "septim/trees/Tree.h"

using namespace septim::trees;

ReadError readError;
std::optional<TreeFile> file = ReadTreeFile(bytes.data(), bytes.size(), readError);
if (!file)
    Log("byte " + std::to_string(readError.offset) + ": " + readError.message);

// Once for each record and seed, on any thread:
GrowSettings settings;
settings.branchDimming = 0.5f; // from the record
settings.leafDimming = 0.7f;
std::string error;
std::optional<Tree> tree = GrowTree(*file, seed, settings, error);

// Each frame, for each tree in sight; 1 is close by and 0 far away:
const Showing show = LevelsAt(*tree, nearness);
DrawBranches(tree->branchLevels[show.branchLevel], show.branches);
DrawLeaves(tree->leaves.data(), tree->leafLevels[show.leafLevel], show.leaves);
DrawLeaves(tree->leaves.data(), tree->leafLevels[show.nextLeafLevel], show.nextLeaves);
DrawPicture(show.picture); // the game's distant picture
```

- **Branches** are triangle lists. All points of all branches of a level are in one mesh.
- **Leaves** are cards that turn toward the viewer. A corner lies at
  `centre + (right * card.right + up * card.top) * cardScale`, with the scale of the level. One buffer serves all
  levels: a level is the first `count` leaves of it.
- **Places in a leaf texture** count from its left and its top. The bark picture goes down as the trunk goes up.
- **Wind:** `windWeight` says how much of its group's turn a point follows. The weights run on from the trunk through
  the branches to the leaves.
- **Collision:** an upright shape of `trunkHeight` and half of `trunkWidth`, and the shapes in `crown`.
- The same file, seed and settings give the same bits on every computer. Growing keeps no state, so several trees can
  grow at once. One takes 2 to 3 milliseconds.
- A file that asks for too much gives an error: more than 100,000 points, 20,000 leaves or 16 branch levels. A level never has
  more than a mesh of the game can hold: 65,535 points and 16,383 leaves.
- Files of mods may lack sections, or have them in another order: see "Files from mods" in FORMAT.md.

## Try files

    tree_info FOLDER or FILE        everything in a file, or a summary of many
    tree_grow FILE SEED...          what comes out: sizes, points, triangles and leaves
