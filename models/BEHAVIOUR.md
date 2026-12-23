# Models: what the part must do

Draft 3, 23 December 2026, by the describing side. For whoever builds the part `models`. This page describes behaviour
only. Together with the game's own files and the measurements beside it, it is what you work from. Do not read Septim's or
viblivion's source.

Source tags: `[seen]` measured with the present reader as a closed box, over all models of the game; `[code]` found in the
present program and written down as behaviour; `[own]` our choice. Names such as `NiNode` stand in the files themselves.

## In short

The game stores its models in `.nif` files and its animations in `.kf` files. Both have the same format: a header, a list
of blocks that point to each other by number, and a list of the blocks to start from. The part reads such a file from
memory and hands over everything in it as plain data. It draws nothing, plays nothing and knows nothing of the game.

- 12,069 files, 1.5 GB unpacked: 9,612 models and 2,457 animations, with 633,000 blocks of 126 kinds. `[seen]`
- Mods add more, mostly in version 20.0.0.4 or 20.0.0.5. `[own]`
- The present reader is **very quick**: 0.29 s of one processor core for all of them together, 12 microseconds for the
  middle one, 4.4 ms for the largest. `[seen]` Unpacking the same files from their archives takes ten times as long.
  Do not expect to win loading time here. What can be won is safety with
  damaged files, fewer allocations, and data that can go to the graphics card and the physics without another round.

## Which files are accepted

| Version | User numbers | Files of the game | Accepted |
|---|---|---|---|
| 20.0.0.5 | 11, 11 | 1,680 | yes |
| 20.0.0.4 | 10 or 11, 11 | 9,730 | yes |
| 10.2.0.0 | 10, 6 to 11 | 498 | yes |
| 10.1.0.101, 10.1.0.106 | 10, 4 or 5 | 91 | yes |
| 10.0.1.0 | none | 41 | yes |
| 10.0.1.2 | none, 1 or 3 | 23 | yes; treated as 10.0.1.1 after its header. One is refused for its kinds, see below |
| 4.2.1.0 | none | 1 | yes |
| 4.0.0.2, 3.3.0.13 | none | 5 | no: "too old" |

`[seen]`, and the limits are `[code]`:

- The first line of text must contain the words `File Format`. The version is taken from the number after that line, not from
  the text.
- Lowest version 4.2.1.0, highest 20.0.0.5. The first user number may be at most 11. A file without user numbers is treated
  as if it had 11.
- Version 10.0.1.101 always counts as having 1 as its first user number, whatever the file says. It does not occur in the game.
- Before version 10.1.0.114 every block begins with a number of four bytes that is not used. `[seen]`
- From 20.0.0.3 on, a byte says whether numbers are stored lowest byte first. All files of the game are. The game would
  also read the other order; the part need not. `[own]`
- **The minimum for the part:** 20.0.0.4 and 20.0.0.5, which is 95% of the files, then 10.2.0.0. The older ones are 156 files
  and may come last. `[own]` They have to come: the game uses some of them.

## What a file holds

`kinds.csv` lists the 126 kinds with their number, files and sizes. `layouts.csv` shows for every kind and version in which
steps the present reader takes the bytes: `4 1xn (4)3 2` is a value of four bytes, a row of single bytes, three values of
four bytes and one of two. That is a measurement, so you can check a field table from public sources (niflib, BSD) against it.
Families:

- **The tree:** `NiNode`, `NiBillboardNode`, `NiCamera`, lights.
- **Shapes:** `NiTriStrips`, `NiTriShape` and their data, skins (`NiSkinInstance`, `NiSkinData`, `NiSkinPartition`), morphs.
- **Looks:** `NiMaterialProperty`, `NiTexturingProperty`, `NiSourceTexture`, `NiAlphaProperty` and eight others.
- **Extra data:** names with a text, a number or bytes. `NiBinaryExtraData` with the name
  `Tangent space (binormal & tangent vectors)` holds per point first all binormals, then all tangents: 24 bytes per point.
- **Animation:** controllers, interpolators, keys, curves (`NiBSpline...`), `NiControllerSequence` with its names.
- **Particles:** `NiParticleSystem` and the `NiPSys...` kinds. What they mean is in the description of the particle part.
- **Physics:** the `bhk...` kinds and `hkPackedNiTriStripsData`. What they mean is for the physics part.

The part reads the values of all of them; for the last two families nothing more than that is asked. `[own]`

**It also says of each block where it begins and how long it is**, both in bytes of the unpacked file. **This is needed, not a
wish:** the game's side is ready and waits for it. The game can then take over one family at a time: what the new part
does not deliver yet is read by the present reader from the same bytes. `[own]` So the order may be: all kinds measured out and
checked, then the values of the tree, the shapes, the looks and the extra data, then animation, particles and physics.

**The game knows 236 names of kinds** `[code]`, more than occur in its files. A kind the reader does not know refuses the whole
file, because before version 20.2 a file does not say how long a block is. `[seen]` Some old names
stand for another kind: `bhkMeshShape` is read as an old form of `bhkNiTriStripsShape`, `NiCollisionSwitch` as an `NiNode`, and
`NiAutoNormalParticles` and `NiRotatingParticles` as `NiParticles`. Of these only the first occurs in the game, once. `[code]`

**Where public descriptions are wrong for this game** `[seen]`: the list of sub-shapes (a count of two bytes, then twelve bytes each)
stands **at the end of `hkPackedNiTriStripsData`**, not at the start of `bhkPackedNiTriStripsShape`, which is always 56 bytes. In the
game's files the shape comes right after its data, so both readings take the same bytes and nothing seems wrong. In a file of
a mod with another order the difference is a refused or broken model. `from` and `size` in the measurements show it, 798 times.

**Facts that hold for every accepted file of the game** `[seen]`:

- The blocks follow each other without a gap, and after the last one comes the closing list. That makes the best test of
  a reader: `from` and `size` of every block are in the measurements. Version 4.2.1.0 has the name of the
  kind in front of each block, and no list of kinds; `from` is missing for its one file.
- 8 files with distant land have up to 235,000 bytes after the closing list. They are accepted; so is any file with bytes
  added at its end.
- 12,059 files start from one block, 2 from two, one from three and one from seven. Models start from an `NiNode` (or an
  `NiBillboardNode`), distant land from `NiTriStrips`, animations from an `NiControllerSequence`.
- No block hangs under two parents, no node has the same child twice, and no block has two properties of one kind.
- 407 nodes have an empty place among their children. It counts as a place: children keep their number.
- At most 21,817 points per shape. No text or number is out of the ordinary: there is no infinity and no not-a-number.
- 232 blocks have a turn whose rows are not of length 1. Hand it over as it is.
- Skins have at most 18 bones per part, always four weights per point, and always a partition.
- Triangles are strips in 95% of the shapes; 609 of those have more than one strip.
- All pictures are in files of their own; none is inside a model.

## Texts

- A text has a length of four bytes and no closing zero. A length of 0 or less means **no text**, which is the same to the
  game as an empty one. `[code]`
- The bytes are handed over as they are, in code page 1252. The game compares names of nodes exactly, capitals included, and
  names of files without regard to capitals. `[code]`
- Names decide much: animations, weapons, clothes and scripts find their node by its name. So: exact. `[code]`
- In `NiControllerSequence` names are places in an `NiStringPalette`. The largest palette in the game is under 3,800 bytes. The
  present reader keeps only 16 bits of such a place, so in a palette over 65,535 bytes names go wrong. Do that better: 32 bits,
  and all bits set means no name. `[code]`

## What reading changes

Everything else is handed over as it stands in the file: for versions 20.0.0.4 and 20.0.0.5 the measurements show no other
changed value; the physics kinds could not be measured. `[seen]` The third column says who does it from now on. `[own]`

| Change | Tag | By |
|---|---|---|
| **Flags of everything with a place** (nodes, shapes, lights, cameras). Bits 1 to 4 say how a thing is updated in every frame, and the game sets them itself: 1, 2 and 3 on, 4 off. (In version 10.1.0.106 it is 1, 2 and 4 on, 3 off, when the model has an `NiControllerManager`.) Before 20.0.0.4 bit 6 is cleared too. Bit 0, hidden, and the others stay. | `[seen]` | The game. The part gives the flags of the file |
| **Flags of a controller:** bit 5, led by an `NiControllerManager`, is worked out by the game before version 10.1.0.109. | `[seen]` | The game |
| **Flags of `NiVertexColorProperty` and `NiZBufferProperty`:** the modes that follow the flags in the file are also put into the flags: for colours the lighting mode in bit 3 and the source in bits 4 and 5, for depth the test in the bits from 2 up. The modes themselves count. | `[seen]` | The game |
| **`NiDefaultAVObjectPalette`:** a list of names and nodes. It is looked up by name; its order is lost. | `[seen]` | The game. The part keeps the order |
| **A particle source that loops** (`NiPSysEmitterCtlr`) and has phase 0 gets a random phase from 0 to 100. | `[seen]` | The game. The part gives 0 |
| **Turning keys** of four numbers: a key that lies more than half a turn from the one before it gets its sign turned round, one after another from the first to the last. After that the first number of a key is limited to -1 to 1. No file of version 20 needs it. | `[code]` | The part |
| **More than 65,535 keys** in one list of turns, places or sizes: the rest is dropped. | `[code]` | Free; the part may keep them |
| **Extra data** is sorted by name, byte by byte. Of two with the same name on one block the first stays. One without a name gets one: the kind up to `ExtraData`, then `ED` and its number in three digits, such as `NiStringED000`. | `[code]` | The game |
| **Pictures:** a second `NiSourceTexture` in a file with the same path, without regard to capitals, is replaced by the first (`same_as` in the measurements; it does not occur in the game). The game also shares pictures between models. | `[seen]` | The game. The part gives them all |
| **`bhkConvexSweepShape`** is replaced by the shape it points to: 10 blocks in 2 files. | `[seen]` | The part gives both; the game picks |
| **`NiVertWeightsExtraData`** is thrown away. It does not occur in the game. | `[code]` | The game |
| **Older versions** are brought to the shape of 20.0.0.5: extra data that formed a chain becomes a list, flags move, an old skin partition moves from the skin data to the skin. | `[code]` | The part: whoever uses it sees one shape |
| **Physics kinds:** numbers are made fit for the physics library. The part gives those of the file. | `[code]` | The game |

Nothing else happens while reading: no optimising, no sorting of triangles, no joining of points, no new normals or bounds.
`[seen]` The bound (a ball) of a shape comes from its file.

## What the game does afterwards

So you know what the data is for. This is not part of the work. `[code]`

- The first block of the closing list becomes the model. When it is no node, all nodes and shapes of that list are put under a
  new one. A first node called `Bip` and two digits gets a new node above it.
- A node called `EditorMarker` goes, when the model's `BSX` number has bit 5. The other bits of that number say: animated,
  physics, ragdoll, complex, flames.
- Each shape gets its shader from its properties and its skin. The normal map and the glow map are found by the name of the
  first picture, with `_n` and `_g` added. The tangents come from the extra data named above; where it is missing they are
  computed. After that the arrays are copied to the graphics card.
- **A model is read once and placed many times.** Places share the points, triangles and pictures; each has its own tree of
  nodes. What the part hands over must therefore not change afterwards.
- Models are read on threads of their own while the player walks, several at a time. No global state.

## What must stay exact, and what is free

Exact: every number and text of the file, the order of blocks and children, the numbers of the blocks, which files are
accepted and which are not. Saves, scripts, collision and animation rest on them.

Free: everything about how it is stored in memory. Suggestions: `[own]`

- One piece of memory per file instead of one per array. The present reader makes 175 allocations for the average file, 10,524
  for the worst, and allocates 1.1 times the size of the file.
- Pointing into the bytes of the file where nothing has to be changed, as long as those bytes live.
- Triangles as a list too, worked out from the strips, for whoever wants them so. Say how strips turn: every second triangle
  has its first two corners exchanged. Keep the strips as well.

**Speed:** all models of the game in at most 0.6 s on the machine of the measurements, one thread, with every check on. That is
twice the present time and still nothing for the player.

## Damaged files

The present reader checks almost nothing. `[seen]`

| What | What happens now | What the part must do |
|---|---|---|
| Empty, no `File Format`, version too old or too new, user number over 11 | Refused, with a reason | The same |
| A kind that is not known | Refused, with the name of the kind | The same |
| **Cut off anywhere** | **The game crashes** | Refused, with a reason |
| A number of blocks that is too high | **The game crashes** | Refused |
| Bytes after the end | Accepted | Accepted |
| A skin while the first user number is under 11 | Accepted, with a warning naming the author and the file. 5 files of the game | Accepted, with a warning |

`[own]` for the rest: a number or a length is checked before it is used. A reference that points outside the list, or to a block of
a family that does not belong there, refuses the file. The same goes for nodes that form a ring. Nothing in a file may lead
to a crash, an endless loop, or more memory than 16 times the size of the file.

**What still came through** in a test with 1,000 files damaged at random, and has to be refused: `[seen]`

- **A stretch of zeros** (14 files). From there on every block reads as zeros and seems fine: no name, no points, nothing in it. All its
  links are 0, so they lead to block 0, which is a node. The real rest of the file then counts as bytes after the end. The sign is
  **a link to a block of a kind that does not belong there.** Check every link, also these: `controller` (a controller), `collision` (a
  collision object), `data`, `skin` and `moreData` of shapes, `data`, `partition` and `bones` of a skin, `target` and `body` of a collision
  object, `shape` of a body, a phantom and of every shape that holds another, `strips`, modifiers, extra data, properties, children,
  and interpolators and their data. No file of the game has a wrong one; the interpolators were not counted.
- **Turns about three axes** (type 4), 1 file. The number in front of the type says how many times the three lists follow. It is 1 in all
  11,913 cases in the game. Anything else is a fault; it is not the number of keys.

For a refused model the game logs the reason and shows its error sign, a model of its own, instead. For a refused animation it logs a line and goes
on without it. So the part must give a reason in words. `[code]`

**Refused in the game itself** `[seen]`, and to stay so: `marker_arrow`, `marker_divine`, `marker_radius`, `marker_temple`,
`marker_travel` (old versions, only for the editor) and `creatures\minotaur\minotaurold.nif`, which has the kind
`BSKeyframeController`.

## How to check a reader

    python3 -I compare_models.py . NEW.jsonl

[README.md](README.md) describes the files. Write one line per model with the keys you have, and add more as you go: what is
missing is counted, not wrong. Begin with `kind`, `from` and `size` of every block. When those are right for all 12,063
files, nearly everything is.

## Not part of the work

Writing models. (The game now copies shape data by writing it to memory and reading it back; Septim gets a copy of its own for that.) Finding and unpacking files. Pictures. Playing animations or particles. Physics. Shaders.

## Questions

Put them in the part's `QUESTIONS.md`. Known to be open: which kinds that do not occur in the game are used by known mods. Until
someone has counted that, the 126 kinds of the game are the work, and the list of 236 is not.
