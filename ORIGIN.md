# Origin of the files

One row per source file. "Contact" is any earlier contact of the author with the code that the part replaces.

| File | Written by | Sources | Contact |
|---|---|---|---|
| `common/tests/Check.h` | timtim32, with Claude | Project Septim's own test helper (`tests/Check.h`, MIT), made smaller | Not a replacement |
| `common/tests/Main.cpp` | timtim32, with Claude | Project Septim's own test helper (`tests/TestMain.cpp`, MIT), made smaller | Not a replacement |
| `common/tests/TestCheck.cpp` | timtim32, with Claude | Own | Not a replacement |
| `tools/bsa.py` | timtim32, with Claude (session `tree-reader-9de358`) | Own; the archive layout from UESP, [BSA File Format](https://en.uesp.net/wiki/Oblivion_Mod:BSA_File_Format) | Not a replacement |
| `tools/check_origin.py` | timtim32, with Claude | Own | Not a replacement |
| `trees/include/septim/trees/TreeFile.h` | timtim32, with Claude (session `tree-reader-9de358`) | The game's tree files, and ByroRedux `crates/spt` (MIT) at `9bbc76bc`, see below | None in this session |
| `trees/src/Fields.h` | timtim32, with Claude (session `tree-reader-9de358`) | The game's tree files, and ByroRedux `crates/spt` (MIT) at `9bbc76bc`, see below | None in this session |
| `trees/src/TreeFile.cpp` | timtim32, with Claude (session `tree-reader-9de358`) | The game's tree files, and ByroRedux `crates/spt` (MIT) at `9bbc76bc`, see below | None in this session |
| `trees/src/WriteBack.h` | timtim32, with Claude (session `tree-reader-9de358`) | The game's tree files | None in this session |
| `trees/tests/TestTreeFile.cpp` | timtim32, with Claude (session `tree-reader-9de358`) | Own; the order of the tags as in `trees/FORMAT.md` | None in this session |
| `trees/tools/TreeInfo.cpp` | timtim32, with Claude (session `tree-reader-9de358`) | Own | None in this session |
| `trees/include/septim/trees/Trunk.h` | timtim32, with Claude (session `tree-reader-9de358`) | Measurements of the describing side, the game's tree files, and public descriptions of the two methods; see `trees/GROWING.md` | None while writing; a note afterwards, see below |
| `trees/src/CurveTable.cpp` | timtim32, with Claude (session `tree-reader-9de358`) | Measurements of the describing side, the game's tree files, and public descriptions of the two methods; see `trees/GROWING.md` | None while writing; a note afterwards, see below |
| `trees/src/CurveTable.h` | timtim32, with Claude (session `tree-reader-9de358`) | Measurements of the describing side, the game's tree files, and public descriptions of the two methods; see `trees/GROWING.md` | None while writing; a note afterwards, see below |
| `trees/src/Exact.cpp` | timtim32, with Claude (session `tree-reader-9de358`) | Own | None while writing; a note afterwards, see below |
| `trees/src/Exact.h` | timtim32, with Claude (session `tree-reader-9de358`) | Own | None while writing; a note afterwards, see below |
| `trees/src/Random.cpp` | timtim32, with Claude (session `tree-reader-9de358`) | Measurements of the describing side, the game's tree files, and public descriptions of the two methods; see `trees/GROWING.md` | None while writing; a note afterwards, see below |
| `trees/src/Random.h` | timtim32, with Claude (session `tree-reader-9de358`) | Measurements of the describing side, the game's tree files, and public descriptions of the two methods; see `trees/GROWING.md` | None while writing; a note afterwards, see below |
| `trees/src/Trunk.cpp` | timtim32, with Claude (session `tree-reader-9de358`) | Measurements of the describing side, the game's tree files, and public descriptions of the two methods; see `trees/GROWING.md` | None while writing; a note afterwards, see below |
| `trees/tools/TrunkInfo.cpp` | timtim32, with Claude (session `tree-reader-9de358`) | Own | None while writing; a note afterwards, see below |
| `trees/tests/TestTrunk.cpp` | timtim32, with Claude (session `tree-reader-9de358`) | Own; `trees/measured/random-by-seed.csv` | The note named below, read before; nothing in it is used |

**ByroRedux and the tree files.** `trees/` rests on the notes and the tag table in `crates/spt` of
[ByroRedux](https://github.com/matiaszanolli/ByroRedux), as they were on 2026-11-18, commit
`9bbc76bc88a1bee7d68e27569f40b5f1b87b4d4a`. No code was copied; its licence is in `licenses/ByroRedux.txt`. From
2026-11-28 those notes also use the format notes of a project under the GPL, so nothing later was used. Before that was
noticed, the session had opened commit `869d93f9f1ef67ce6ff1453d1811e27454ef0dae` and seen its list of files, the
paragraphs that tell of that source, some lines a search found, and the names it gives to the tags 1000, 1006, 1014, 2000,
2001 and 2003. The names here come from the game's files or from the older notes; 2001 and 2003 have none, because the
files do not show what they are.

**A note that was not meant for the building side.** On 2026-12-23, after the files for the random numbers, the curves
and the trunk were written, the session `tree-reader-9de358` opened `tree-measurements.md` in the notes folder that the
sessions share. Its writer had read the old tree code, and it says at the top that whoever builds the tree part must not
read it. It holds no source code, but statements about what the old program does: the collision of trunks and crowns,
which seed a tree gets, wind when a switch is missing, sizes and counts of the trees, and that a part of the shape comes
from a second row of random numbers, started from a number in the file. The commit that adds this paragraph holds the
growing code as it was before that. Nothing in it rests on the note.

## The describing side

The descriptions are written by people and sessions that do know the present program. They write no code for a part.
What could only be learned from the source of a replaced library is not passed on: it is measured, or it stays unknown.

| Page | Written by | Based on |
|---|---|---|
| `movie/BEHAVIOUR.md` | timtim32, with Claude, 2026-12-23 | Project Septim's program and the movie files of the game |
| `trees/MEASURED.md`, `trees/measured/` | timtim32, with Claude, 2026-12-23 | The present program as a closed box, with changed copies of tree files |
| `trees/BEHAVIOUR.md` | timtim32, with Claude, 2026-12-23 | Project Septim's program, and the tree files and records of the game |
