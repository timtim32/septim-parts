# Origin of the files

One row per source file. "Contact" is any earlier contact of the author with the code that the part replaces.

| File | Written by | Sources | Contact |
|---|---|---|---|
| `common/tests/Check.h` | timtim32, with Claude | Project Septim's own test helper (`tests/Check.h`, MIT), made smaller | Not a replacement |
| `common/tests/Main.cpp` | timtim32, with Claude | Project Septim's own test helper (`tests/TestMain.cpp`, MIT), made smaller | Not a replacement |
| `common/tests/TestCheck.cpp` | timtim32, with Claude | Own | Not a replacement |
| `common/include/septim/common/Frame.h` | timtim32, with Claude, session `tree-part`, then `render-part` | `foliage/BEHAVIOUR.md`, `ground/BEHAVIOUR.md`; begun in `foliage` and `shadows` | None |
| `common/include/septim/common/Bytes.h` | timtim32, with Claude, session `room-files` | Own; the hash is FNV-1a, in the public domain, written out from memory | None |
| `common/shaders/rows.glsl` | timtim32, with Claude, session `tree-part` | Own; begun in `foliage` | None |
| `common/shaders/to_screen.glsl` | timtim32, with Claude, session `render-part`, then `tree-part` | Own; begun in `shadows` | None |
| `common/shaders/bones.glsl` | timtim32, with Claude, session `render-part`, then `tree-part` | `shadows/BEHAVIOUR.md`; begun in `shadows`; the public specification of GLSL | None |
| `common/shaders/light.glsl` | timtim32, with Claude, session `tree-part` | `foliage/BEHAVIOUR.md`; begun in `foliage`; the public specification of GLSL | None |
| `common/shaders/crowns.glsl` | timtim32, with Claude, session `render-part` | `ground/BEHAVIOUR.md`, `things/BEHAVIOUR.md`; the public specification of GLSL | None |
| `common/tests/TestFrame.cpp` | timtim32, with Claude, session `tree-part`, then `render-part` | Own; what it expects follows from `things/BEHAVIOUR.md` and `ground/BEHAVIOUR.md` | None |
| `common/tests/TestBytes.cpp` | timtim32, with Claude, session `room-files` | Own | None |
| `common/tests/card/Card.h` | timtim32, with Claude, session `tree-part`, then `render-part` | Own; begun as `shadows/tests/Card.h`, then in `foliage` | None |
| `common/tests/card/Card.cpp` | timtim32, with Claude, session `tree-part`, then `render-part` | Own; begun as `shadows/tests/Card.cpp`, then in `foliage`; the public specification of Vulkan | None |
| `common/tests/card/Made.h` | timtim32, with Claude, session `render-part` | Own; put together from the card tests of the parts | None |
| `common/tests/card/CardTest.h` | timtim32, with Claude, session `render-part` | Own; put together from the card tests of the parts | None |
| `common/tests/card/Recording.h` | timtim32, with Claude, session `tree-part`, then `render-part` | Own; begun in `foliage`; the layout of the recordings of the describing side; the public description of DDS files | None |
| `common/tests/card/CrownCase.h` | timtim32, with Claude, session `render-part` | Own, begun in `ground`; the layout of the points of the describing side | None |
| `common/files/include/septim/files/Source.h` | timtim32, with Claude, session `room-files` | Own | Not a replacement |
| `common/files/include/septim/files/Unpack.h` | timtim32, with Claude, session `room-files` | Own; the public RFC 1950 and RFC 1951 | Not a replacement |
| `common/files/src/Unpack.cpp` | timtim32, with Claude, session `room-files` | Own; the public RFC 1950 and RFC 1951 | Not a replacement |
| `common/files/tests/Made.h` | timtim32, with Claude, session `room-files` | Own; the public RFC 1950 and RFC 1951 | Not a replacement |
| `common/files/tests/Packed.h` | timtim32, with Claude, session `room-files` | Own words and bytes, packed by the `zlib` module of Python | Not a replacement |
| `common/files/tests/TestUnpack.cpp` | timtim32, with Claude, session `room-files` | Own; what zlib itself says of the same bytes | Not a replacement |
| `tools/bsa.py` | timtim32, with Claude (session `tree-reader-9de358`) | Own; the archive layout from UESP, [BSA File Format](https://en.uesp.net/wiki/Oblivion_Mod:BSA_File_Format) | Not a replacement |
| `tools/check_origin.py` | timtim32, with Claude | Own | Not a replacement |
| `tools/test_check_origin.py` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own | Not a replacement |
| `tools/damage/CountMemory.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; after `faces/tests/CountMemory.h` | Not a replacement |
| `tools/damage/CountMemory.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; after `faces/tests/CountMemory.cpp` | Not a replacement |
| `tools/damage/Damage.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own | Not a replacement |
| `tools/damage/Damage.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; the numbers that look like chance after Steele, Lea and Flood, "Fast splittable pseudorandom number generators", 2014 | Not a replacement |
| `tools/damage/Reader.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own | Not a replacement |
| `tools/damage/Main.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; the public documentation of the sanitizers | Not a replacement |
| `tools/damage/TryModels.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own | None |
| `tools/damage/TryPictures.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own | None |
| `tools/damage/TryFaces.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; what it does with a file after `faces/tests/TestDamage.cpp` | None |
| `tools/damage/TryAnimation.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own | None |
| `tools/damage/TryTrees.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own | None |
| `tools/damage/TryMovie.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own | None |
| `tools/damage/TryArchives.cpp` | timtim32, with Claude, session `room-files` | Own | None |
| `tools/damage/TryRecords.cpp` | timtim32, with Claude, session `room-files` | Own | None |
| `tools/files/GameFiles.cpp` | timtim32, with Claude, session `room-files` | Own; the public documentation of Windows and Linux for the memory of a program | Not a replacement |
| `tools/files/FromRecords.h` | timtim32, with Claude, session `room-files` | Own | Not a replacement |
| `tools/files/TestFromRecords.cpp` | timtim32, with Claude, session `room-files` | Own | Not a replacement |
| `tools/files/compare.py` | timtim32, with Claude, session `room-files` | Own; the game's main data file, and facts of the UESP wiki as a web search gave them; see `records/FORMAT.md` | Not a replacement |
| `movie/include/septim/movie/Place.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md` | None |
| `movie/src/Place.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md` | None |
| `movie/tests/TestPlace.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md` | None |
| `movie/include/septim/movie/Movie.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md` | None |
| `movie/include/septim/movie/Source.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md`, own | None |
| `movie/src/SampleQueue.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own | None |
| `movie/src/Playback.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md`, own | None |
| `movie/src/PossibleFacts.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md`, own | None |
| `movie/src/Playback.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md`, own | None |
| `movie/src/Movie.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md`, own | None |
| `movie/tests/Fakes.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own | None |
| `movie/tests/TestPlayback.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md` | None |
| `movie/tests/TestMovie.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md` | None |
| `movie/include/septim/movie/OpenFile.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md` | None |
| `movie/src/FfmpegSource.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md`, FFmpeg's public headers and API documentation, the nine movies of the game to try it on | None |
| `movie/tests/TestDecoder.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own, files made with the `ffmpeg` program | None |
| `movie/src/Colours.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md`; the numbers of BT.601 | None |
| `movie/src/Colours.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; the formula of BT.601 | None |
| `movie/tests/TestColours.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; the formula and the colour bars of BT.601 | None |
| `movie/tools/PlayFiles.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own, FFmpeg's public headers | None |
| `trees/include/septim/trees/TreeFile.h` | timtim32, with Claude (session `tree-reader-9de358`, then the session of the movie part) | The game's tree files, and ByroRedux `crates/spt` (MIT) at `9bbc76bc`, see below | None in this session |
| `trees/src/Fields.h` | timtim32, with Claude (session `tree-reader-9de358`, then the session of the movie part) | The game's tree files, and ByroRedux `crates/spt` (MIT) at `9bbc76bc`, see below | None in this session |
| `trees/src/TreeFile.cpp` | timtim32, with Claude (session `tree-reader-9de358`) | The game's tree files, and ByroRedux `crates/spt` (MIT) at `9bbc76bc`, see below | None in this session |
| `trees/src/WriteBack.h` | timtim32, with Claude (session `tree-reader-9de358`) | The game's tree files | None in this session |
| `trees/tests/Made.h` | timtim32, with Claude (session `tree-reader-9de358`, and the session of the movie part) | Own; the order of the tags as in `trees/FORMAT.md`; begun in `TestTreeFile.cpp` and `TestTree.cpp` | None in this session |
| `trees/tests/TestTreeFile.cpp` | timtim32, with Claude (session `tree-reader-9de358`) | Own; the order of the tags as in `trees/FORMAT.md` | None in this session |
| `trees/tools/TreeInfo.cpp` | timtim32, with Claude (session `tree-reader-9de358`) | Own | None in this session |
| `trees/src/CurveTable.cpp` | timtim32, with Claude (session `tree-reader-9de358`) | Measurements of the describing side, the game's tree files, and public descriptions of the two methods; see `trees/GROWING.md` | None while writing; see "A note" below |
| `trees/src/CurveTable.h` | timtim32, with Claude (session `tree-reader-9de358`) | Measurements of the describing side, the game's tree files, and public descriptions of the two methods; see `trees/GROWING.md` | None while writing; see "A note" below |
| `trees/src/Exact.cpp` | timtim32, with Claude (session `tree-reader-9de358`, then the session of the movie part) | Own | None while writing; see "A note" below |
| `trees/src/Exact.h` | timtim32, with Claude (session `tree-reader-9de358`, then the session of the movie part) | Own | None while writing; see "A note" below |
| `trees/src/Random.cpp` | timtim32, with Claude (session `tree-reader-9de358`) | Measurements of the describing side, the game's tree files, and public descriptions of the two methods; see `trees/GROWING.md` | None while writing; see "A note" below |
| `trees/src/Random.h` | timtim32, with Claude (session `tree-reader-9de358`) | Measurements of the describing side, the game's tree files, and public descriptions of the two methods; see `trees/GROWING.md` | None while writing; see "A note" below |
| `trees/src/Trunk.cpp` | timtim32, with Claude (session `tree-reader-9de358`, then the session of the movie part) | Measurements of the describing side, the game's tree files, and public descriptions of the two methods; see `trees/GROWING.md` | None while writing; see "A note" below |
| `trees/src/Branches.cpp` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | Measurements of the describing side; see `trees/GROWING.md` | None |
| `trees/include/septim/trees/Tree.h` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | `trees/BEHAVIOUR.md` | None |
| `trees/src/Branches.h` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | Measurements of the describing side; see `trees/GROWING.md` | None |
| `trees/src/Rings.h` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | Own | None |
| `trees/src/StemMesh.h` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | Own | None |
| `trees/src/StemMesh.cpp` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | Measurements of the describing side, and public descriptions of the `rand()` of Microsoft's C library; see `trees/GROWING.md` | None |
| `trees/src/Tree.cpp` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | Measurements of the describing side; see `trees/GROWING.md` | None |
| `trees/src/Trunk.h` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | Measurements of the describing side; see `trees/GROWING.md` | None |
| `trees/tests/TestTree.cpp` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | Own | None |
| `trees/tools/TreeGrow.cpp` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | Own | None |
| `trees/src/Stem.h` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | Measurements of the describing side, and the trunk code before it; see `trees/GROWING.md` | None |
| `trees/src/Stem.cpp` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | Measurements of the describing side, and the trunk code before it; see `trees/GROWING.md` | None |
| `trees/tests/TestBranches.cpp` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | Own | None |
| `trees/tests/TestTrunk.cpp` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | Own, with `trees/measured/random-by-seed.csv` | None |
| `models/include/septim/models/Blocks.h` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | niflib (BSD) at `e2916618`, and the game's model files; see `models/FORMAT.md` | None |
| `models/include/septim/models/Kinds.h` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | niflib (BSD) at `e2916618`, and the game's model files; see `models/FORMAT.md` | None |
| `models/include/septim/models/Model.h` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | Own | None |
| `models/src/Fields.h` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | niflib (BSD) at `e2916618`, and the game's model files; see `models/FORMAT.md` | None |
| `models/src/Memory.h` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | Own | None |
| `models/src/Reader.h` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | Own | None |
| `models/src/Model.cpp` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | niflib (BSD) at `e2916618`, and the game's model files; see `models/FORMAT.md` | None |
| `models/src/WriteBack.h` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | Own, with the frame of the file as in `models/FORMAT.md` | None |
| `models/tests/Made.h` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | Own; begun in `TestModels.cpp` | None |
| `models/tests/TestModels.cpp` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | Own; the layout of the files made by hand as in `models/FORMAT.md` | None |
| `models/tools/ModelInfo.cpp` | timtim32, with Claude (the session of the movie part, in `~/Projects/septim-parts`) | Own | None |
| `models/include/septim/models/Looks.h` | timtim32, with Claude, session `room-files` | `models/BEHAVIOUR.md`, `models/FORMAT.md`; measured on the game's files | None |
| `models/include/septim/models/Solids.h` | timtim32, with Claude, session `room-files` | `models/BEHAVIOUR.md`, `models/FORMAT.md`, `bodies/README.md`; measured on the game's files | None |
| `models/src/Looks.cpp` | timtim32, with Claude, session `room-files` | `models/BEHAVIOUR.md`, `models/FORMAT.md`; the ways on the surface by textbook mathematics | None |
| `models/src/Solids.cpp` | timtim32, with Claude, session `room-files` | `models/BEHAVIOUR.md`, `models/FORMAT.md`; measured on the game's files | None |
| `models/src/Tree.h` | timtim32, with Claude, session `room-files` | Own; begun in `models/src/Looks.cpp` | None |
| `models/tests/Hand.h` | timtim32, with Claude, session `room-files` | Own; taken out of `TestModels.cpp` | None |
| `models/tests/TestLooks.cpp` | timtim32, with Claude, session `room-files` | Own | None |
| `models/tests/TestSolids.cpp` | timtim32, with Claude, session `room-files` | Own | None |
| `models/include/septim/models/Nodes.h` | timtim32, with Claude, session `animation-things-and-movers` | `models/BEHAVIOUR.md`, `models/FORMAT.md` | None |
| `models/include/septim/models/Skins.h` | timtim32, with Claude, session `animation-things-and-movers` | `models/FORMAT.md`; measured on the game's files | None |
| `models/src/Nodes.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `models/BEHAVIOUR.md`, `models/FORMAT.md` | None |
| `models/src/Skins.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `models/FORMAT.md`; measured on the game's files | None |
| `models/tests/TestNodes.cpp` | timtim32, with Claude, session `animation-things-and-movers` | Own; the layout of the files made by hand as in `models/FORMAT.md` | None |
| `animation/include/septim/animation/AnimationData.h` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | `animation/BEHAVIOUR.md` | None |
| `animation/include/septim/animation/Animation.h` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | `animation/BEHAVIOUR.md` | None |
| `animation/src/Numbers.h` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | Own | None |
| `animation/src/Turns.h` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | `animation/BEHAVIOUR.md`; the shortest way between two turns at even speed is textbook mathematics | None |
| `animation/src/Channels.h` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | `animation/BEHAVIOUR.md`; public descriptions of B-splines (Cox and de Boor) and of the way of Shoemake (1987) | None |
| `animation/src/Make.cpp` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | `animation/BEHAVIOUR.md`; the published method of Kochanek and Bartels (1984) | None |
| `animation/src/Animation.cpp` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | `animation/BEHAVIOUR.md` | None |
| `animation/tests/TestCases.cpp` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | Own, with the made-up tracks of the describing side in `animation/tests/cases/` | None |
| `animation/tests/TestPlayer.cpp` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | `animation/BEHAVIOUR.md`, own | None |
| `animation/tests/TestValues.cpp` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | `animation/BEHAVIOUR.md`, own | None |
| `animation/tests/TestHostile.cpp` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | Own | None |
| `animation/tools/Json.h` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | Own | None |
| `animation/tools/Measured.h` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | Own; the layout of the measurements of the describing side | None |
| `animation/tools/Compare.cpp` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | `animation/BEHAVIOUR.md`, own | None |
| `particles/include/septim/particles/Description.h` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | `particles/BEHAVIOUR.md`, and the measurement format of the describing side | None |
| `particles/include/septim/particles/Effect.h` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | `particles/BEHAVIOUR.md` | None |
| `particles/include/septim/particles/Timeline.h` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | `particles/BEHAVIOUR.md` | None |
| `particles/src/Checks.h` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | Own | None |
| `particles/src/Births.cpp` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | `particles/BEHAVIOUR.md` and the measurements of the describing side | None |
| `particles/src/Copy.cpp` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | `particles/BEHAVIOUR.md` | None |
| `particles/src/Effect.cpp` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | `particles/BEHAVIOUR.md` | None |
| `particles/src/Exact.cpp` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | Own, with the series of Taylor | None |
| `particles/src/Exact.h` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | Own | None |
| `particles/src/Forces.cpp` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | `particles/BEHAVIOUR.md` and the measurements of the describing side; the midpoint (leapfrog) method is general mathematics | None |
| `particles/src/Geometry.h` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | Own | None |
| `particles/src/Random.h` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | SplitMix64, a published method (Steele, Lea and Flood, 2014; put in the public domain by Vigna), written anew | None |
| `particles/src/System.cpp` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | `particles/BEHAVIOUR.md` and the measurements of the describing side | None |
| `particles/src/System.h` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | `particles/BEHAVIOUR.md` | None |
| `particles/src/Timeline.cpp` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | `particles/BEHAVIOUR.md` | None |
| `particles/tests/CountMemory.cpp` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | Own | None |
| `particles/tests/CountMemory.h` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | Own | None |
| `particles/tests/Made.h` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | Own | None |
| `particles/tests/TestCases.cpp` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | Own, with `particles/measured/cases.json` | None |
| `particles/tests/TestParticles.cpp` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | Own; the numbers it expects follow from `particles/BEHAVIOUR.md` | None |
| `particles/tests/TestRules.cpp` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | Own; the numbers it expects follow from `particles/BEHAVIOUR.md` and the made-up cases of the describing side | None |
| `particles/tests/TestTimeline.cpp` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | Own; the numbers it expects follow from `particles/BEHAVIOUR.md` | None |
| `particles/tools/EffectFile.h` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | The measurement format of the describing side | None |
| `particles/tools/Json.h` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | Own | None |
| `particles/tools/Measure.h` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | The measurement format of the describing side | None |
| `particles/tools/ParticleMeasure.cpp` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | The measurement format of the describing side | None |
| `particles/tools/ParticleTime.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; FNV-1a, public domain | None |
| `particles/measured/compare_particles.py` | timtim32, with Claude (the describing side) | From the describing side, with its measurements | Written by the describing side, not by a builder |
| `common/tests/Json.h` | timtim32, with Claude (an agent for `particles`, started from the session of the movie part) | Own; the same as `particles/tools/Json.h` | Not a replacement |
| `geometry/include/septim/geometry/Layout.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `geometry/BEHAVIOUR.md` | None |
| `geometry/include/septim/geometry/Rows.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `geometry/BEHAVIOUR.md` | None |
| `geometry/include/septim/geometry/Pieces.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `geometry/BEHAVIOUR.md`, own | None |
| `geometry/src/Layout.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `geometry/BEHAVIOUR.md` and its table of layouts | None |
| `geometry/src/Rows.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `geometry/BEHAVIOUR.md` | None |
| `geometry/src/Pieces.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; the smallest piece that fits is a well-known method | None |
| `geometry/tests/TestCases.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `geometry/BEHAVIOUR.md` and its cases | None |
| `geometry/tests/TestPieces.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own | None |
| `geometry/tests/TestRows.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; the numbers it expects follow from `geometry/BEHAVIOUR.md` | None |
| `geometry/tests/make_cases.py` | timtim32, with Claude (the describing side) | `geometry/BEHAVIOUR.md` and made-up numbers | Written by the describing side, not by a builder |
| `animation/include/septim/animation/Clock.h` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | `animation/BEHAVIOUR.md` | None |
| `animation/include/septim/animation/Binding.h` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | `animation/BEHAVIOUR.md` | None |
| `animation/include/septim/animation/Player.h` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | `animation/BEHAVIOUR.md` | None |
| `animation/src/Clock.cpp` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | `animation/BEHAVIOUR.md` | None |
| `animation/src/Binding.cpp` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | `animation/BEHAVIOUR.md` | None |
| `animation/src/Text.h` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | Own | None |
| `animation/src/Player.cpp` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | `animation/BEHAVIOUR.md`, own | None |
| `animation/tools/ComparePlays.cpp` | timtim32, with Claude (an agent for `animation`, started from the session of the movie part) | `animation/BEHAVIOUR.md`, own | None |
| `animation/src/Remainder.h` | timtim32, with Claude, session `tree-part` | `animation/BEHAVIOUR.md` chapter 11; a curve of the fifth degree with given ends is textbook mathematics | None |
| `animation/tests/TestSoft.cpp` | timtim32, with Claude, session `tree-part` | `animation/BEHAVIOUR.md` chapter 11, own | None |
| `animation/include/septim/animation/Row.h` | timtim32, with Claude, session `animation-things-and-movers` | Own | None |
| `animation/include/septim/animation/Thing.h` | timtim32, with Claude, session `animation-things-and-movers` | `animation/BEHAVIOUR.md` chapter 12 | None |
| `animation/src/Thing.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `animation/BEHAVIOUR.md` chapter 12, own | None |
| `animation/tests/TestThing.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `animation/BEHAVIOUR.md` chapter 12, own | None |
| `animation/tools/CompareThings.cpp` | timtim32, with Claude, session `animation-things-and-movers` | Own; the layout of the recordings of the describing side | None |
| `animation/include/septim/animation/Movers.h` | timtim32, with Claude, session `animation-things-and-movers` | `animation/BEHAVIOUR.md` chapter 13 | None |
| `animation/include/septim/animation/Shapes.h` | timtim32, with Claude, session `animation-things-and-movers` | `animation/BEHAVIOUR.md` chapter 13 | None |
| `animation/src/Movers.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `animation/BEHAVIOUR.md` chapter 13, own | None |
| `animation/src/Shapes.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `animation/BEHAVIOUR.md` chapter 13 | None |
| `animation/tests/TestMovers.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `animation/BEHAVIOUR.md` chapter 13, own | None |
| `moving-models/include/septim/moving-models/Moving.h` | timtim32, with Claude, session `animation-things-and-movers` | `models/FORMAT.md`, `animation/BEHAVIOUR.md`; measured on the game's files. A first try at the same task by another building session (`Moving.cpp` of its room, not in this repository) was read | None |
| `moving-models/src/Moving.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `models/FORMAT.md`, `animation/BEHAVIOUR.md`; measured on the game's files; as above | None |
| `moving-models/src/Tracks.h` | timtim32, with Claude, session `animation-things-and-movers` | Own | None |
| `moving-models/src/Tracks.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `models/FORMAT.md`, `animation/BEHAVIOUR.md`; measured on the game's files | None |
| `moving-models/tests/Made.h` | timtim32, with Claude, session `animation-things-and-movers` | Own | None |
| `moving-models/tests/TestMoving.cpp` | timtim32, with Claude, session `animation-things-and-movers` | Own | None |
| `tools/files/MovingFiles.cpp` | timtim32, with Claude, session `animation-things-and-movers` | Own | None |
| `tools/files/PersonFiles.cpp` | timtim32, with Claude, session `animation-things-and-movers` | Own; the game's main data file | None |
| `tools/files/WeatherFiles.cpp` | timtim32, with Claude, session `animation-things-and-movers` | Own | None |
| `tools/files/WeatherOf.h` | timtim32, with Claude, session `animation-things-and-movers` | Own | None |
| `tools/files/TerrainOf.h` | timtim32, with Claude, session `room-files` | `terrain/BEHAVIOUR.md`, `records/FORMAT.md` | None |
| `tools/files/TerrainFiles.cpp` | timtim32, with Claude, session `room-files` | Own; the points and what it expects are those of the page of the describing side about the ground | None |
| `rules/include/septim/rules/Blows.h` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md` | None |
| `rules/include/septim/rules/Liking.h` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md` | None |
| `rules/include/septim/rules/Prices.h` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md` | None |
| `rules/include/septim/rules/Settings.h` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md` | None |
| `rules/include/septim/rules/Skills.h` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md` | None |
| `rules/include/septim/rules/Stealth.h` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md` | None |
| `rules/include/septim/rules/Steps.h` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md` | None |
| `rules/include/septim/rules/Values.h` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md` | None |
| `rules/include/septim/rules/Walking.h` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md` | None |
| `rules/src/Blows.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md` | None |
| `rules/src/Liking.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md` | None |
| `rules/src/Prices.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md` | None |
| `rules/src/Settings.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md` | None |
| `rules/src/Skills.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md` | None |
| `rules/src/Stealth.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md` | None |
| `rules/src/Steps.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md` | None |
| `rules/src/Sums.h` | timtim32, with Claude, session `animation-things-and-movers` | Own | None |
| `rules/src/Values.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md` | None |
| `rules/src/Walking.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md` | None |
| `rules/tests/Page.h` | timtim32, with Claude, session `animation-things-and-movers` | Own | None |
| `rules/tests/TestBlows.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md`, own | None |
| `rules/tests/TestLiking.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md`, own | None |
| `rules/tests/TestPrices.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md`, own | None |
| `rules/tests/TestSettings.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md`, own | None |
| `rules/tests/TestSkills.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md`, own | None |
| `rules/tests/TestStealth.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md`, own | None |
| `rules/tests/TestStrange.cpp` | timtim32, with Claude, session `animation-things-and-movers` | Own | None |
| `rules/tests/TestValues.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md`, own | None |
| `rules/tests/TestWalking.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `rules/BEHAVIOUR.md`, own | None |
| `weather/include/septim/weather/Clock.h` | timtim32, with Claude, session `animation-things-and-movers` | `weather/BEHAVIOUR.md` | None |
| `weather/include/septim/weather/Falling.h` | timtim32, with Claude, session `animation-things-and-movers` | `weather/BEHAVIOUR.md` | None |
| `weather/include/septim/weather/Look.h` | timtim32, with Claude, session `animation-things-and-movers` | `weather/BEHAVIOUR.md` | None |
| `weather/include/septim/weather/Settings.h` | timtim32, with Claude, session `animation-things-and-movers` | `weather/BEHAVIOUR.md` | None |
| `weather/include/septim/weather/Sky.h` | timtim32, with Claude, session `animation-things-and-movers` | `weather/BEHAVIOUR.md` | None |
| `weather/include/septim/weather/Weather.h` | timtim32, with Claude, session `animation-things-and-movers` | `weather/BEHAVIOUR.md` | None |
| `weather/src/Clock.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `weather/BEHAVIOUR.md` | None |
| `weather/src/Falling.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `weather/BEHAVIOUR.md` | None |
| `weather/src/Look.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `weather/BEHAVIOUR.md` | None |
| `weather/src/Settings.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `weather/BEHAVIOUR.md` | None |
| `weather/src/Sky.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `weather/BEHAVIOUR.md` | None |
| `weather/src/Sums.h` | timtim32, with Claude, session `animation-things-and-movers` | Own | None |
| `weather/src/Weather.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `weather/BEHAVIOUR.md` | None |
| `weather/tests/Made.h` | timtim32, with Claude, session `animation-things-and-movers` | Own | None |
| `weather/tests/TestClock.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `weather/BEHAVIOUR.md`, own | None |
| `weather/tests/TestFalling.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `weather/BEHAVIOUR.md`, own | None |
| `weather/tests/TestLook.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `weather/BEHAVIOUR.md`, own | None |
| `weather/tests/TestSky.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `weather/BEHAVIOUR.md`, own | None |
| `weather/tests/TestStrange.cpp` | timtim32, with Claude, session `animation-things-and-movers` | Own | None |
| `core/include/septim/core/Numbers.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `core/BEHAVIOUR.md`; the order of the sums was found by trying against measured answers | None |
| `core/include/septim/core/Points.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `core/BEHAVIOUR.md`; the order of the sums was found by trying against measured answers | None |
| `core/include/septim/core/Matrix.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `core/BEHAVIOUR.md`; the order of the sums was found by trying against measured answers | None |
| `core/include/septim/core/Turn.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `core/BEHAVIOUR.md`; the order of the sums was found by trying against measured answers; K. Shoemake, "Animating Rotation with Quaternion Curves" (1985) | None |
| `core/include/septim/core/Placement.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `core/BEHAVIOUR.md`; the order of the sums was found by trying against measured answers | None |
| `core/include/septim/core/Colour.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `core/BEHAVIOUR.md` | None |
| `core/include/septim/core/Shapes.h` | timtim32, with Claude, session in `~/Projects/septim-parts`, then session `render-part` | `core/BEHAVIOUR.md`, `core/SIGHT.md` | None |
| `core/src/Points.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `core/BEHAVIOUR.md` | None |
| `core/src/Matrix.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `core/BEHAVIOUR.md`; the order of the sums was found by trying against measured answers; the method of Jacobi for the principal axes, from textbooks | None |
| `core/src/Turn.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `core/BEHAVIOUR.md`; the order of the sums was found by trying against measured answers; K. Shoemake, "Quaternion Calculus and Fast Animation" (1987) | None |
| `core/src/Placement.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `core/BEHAVIOUR.md` | None |
| `core/src/Shapes.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `core/BEHAVIOUR.md`; the order of the sums was found by trying against measured answers | None |
| `core/tests/TestBits.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; FNV-1a, public domain | None |
| `core/include/septim/core/Array.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `core/LISTS.md` | None |
| `core/include/septim/core/Set.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `core/LISTS.md` | None |
| `core/include/septim/core/Slots.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own | None |
| `core/include/septim/core/List.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `core/LISTS.md` | None |
| `core/tests/Counted.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own | None |
| `core/tests/TestLists.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; what it expects follows from `core/LISTS.md` | None |
| `core/tools/ListsCompare.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; the layout of the measurements of the describing side | None |
| `core/tools/ListsTime.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own | None |
| `core/tests/TestCore.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; what it expects follows from `core/BEHAVIOUR.md` | None |
| `core/tools/CoreCompare.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts`, then session `render-part` | Own; the limits of `core/BEHAVIOUR.md` and `core/SIGHT.md` | None |
| `core/include/septim/core/Table.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `core/LISTS.md` | None |
| `core/include/septim/core/TextTable.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `core/LISTS.md`; the number of a text was found from the measurements of the describing side | None |
| `core/include/septim/core/Pool.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `core/LISTS.md` | None |
| `core/tests/TestTables.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; what it expects follows from `core/LISTS.md` | None |
| `core/include/septim/core/Camera.h` | timtim32, with Claude, session `render-part` | `core/SIGHT.md` | None |
| `core/include/septim/core/Rays.h` | timtim32, with Claude, session `render-part` | `core/SIGHT.md`; the test of a ray against a triangle by the signs of three volumes, known from books | None |
| `core/src/Camera.cpp` | timtim32, with Claude, session `render-part` | `core/SIGHT.md`; two views are held apart by the theorem of the separating axis, known from books | None |
| `core/tests/TestSight.cpp` | timtim32, with Claude, session `render-part` | Own; what it expects follows from `core/SIGHT.md` | None |
| `core/tools/SightTime.cpp` | timtim32, with Claude, session `render-part` | Own | None |
| `core/include/septim/core/Bones.h` | timtim32, with Claude, session `drawing` | `core/BONES.md` | None |
| `core/src/Bones.cpp` | timtim32, with Claude, session `drawing` | `core/BONES.md`; the order of the sum in `common/shaders/bones.glsl` | None |
| `core/tests/TestBones.cpp` | timtim32, with Claude, session `drawing` | Own; what it expects follows from `core/BONES.md`; one sum copied from `common/shaders/bones.glsl` to hold the part against | None |
| `core/tools/BonesTime.cpp` | timtim32, with Claude, session `drawing` | Own | None |
| `core/include/septim/core/Files.h` | timtim32, with Claude, session `render-part` | `core/FILES.md` | None |
| `core/THREADS.md` | The describing side, 2026-12-24 | What the present program does, written down as behaviour, and own choices; each line there says which |
| `core/src/Files.cpp` | timtim32, with Claude, session `render-part` | `core/FILES.md`; the public documentation of POSIX and of Windows | None |
| `core/tests/TempFolder.h` | timtim32, with Claude, session `render-part` | Own | None |
| `core/tests/TestFiles.cpp` | timtim32, with Claude, session `render-part` | Own; what it expects follows from `core/FILES.md`; the public documentation of POSIX and of Windows | None |
| `core/tools/FilesCompare.cpp` | timtim32, with Claude, session `render-part` | Own; `core/FILES.md`; the layout of the measurements of the describing side | None |
| `core/include/septim/core/Threads.h` | timtim32, with Claude, session `tree-part` | `core/THREADS.md`; the public documentation of the three systems | None |
| `core/src/Threads.cpp` | timtim32, with Claude, session `tree-part` | `core/THREADS.md`; the rules of C++ for the order of memory; the public documentation of the three systems | None |
| `core/src/Sleep.h` | timtim32, with Claude, session `tree-part` | Own | None |
| `core/src/Sleep.cpp` | timtim32, with Claude, session `tree-part` | The public documentation of `futex`, `WaitOnAddress`, `os_sync_wait_on_address` and POSIX threads | None |
| `core/src/SleepLock.h` | timtim32, with Claude, session `tree-part` | The third lock of Ulrich Drepper, "Futexes are tricky" (2011), a published method, written anew | None |
| `core/tests/ThreadTrials.h` | timtim32, with Claude, session `tree-part` | `core/THREADS.md`, own | None |
| `core/tests/TestThreads.cpp` | timtim32, with Claude, session `tree-part` | `core/THREADS.md`, own | None |
| `core/tools/ThreadsTrials.cpp` | timtim32, with Claude, session `tree-part` | `core/THREADS.md`, own | None |
| `core/tools/ThreadsTime.cpp` | timtim32, with Claude, session `tree-part` | Own | None |
| `core/tools/FilesTime.cpp` | timtim32, with Claude, session `render-part` | Own | None |
| `scene/include/septim/scene/Held.h` | timtim32, with Claude, session `tree-of-objects` | `scene/BEHAVIOUR.md` | None |
| `scene/include/septim/scene/Thing.h` | timtim32, with Claude, session `tree-of-objects` | `scene/BEHAVIOUR.md` | None |
| `scene/src/Thing.cpp` | timtim32, with Claude, session `tree-of-objects` | `scene/BEHAVIOUR.md` | None |
| `scene/include/septim/scene/Text.h` | timtim32, with Claude, session `tree-of-objects` | `scene/BEHAVIOUR.md`; the sum of a text is FNV-1a, of Fowler, Noll and Vo, in the public domain | None |
| `scene/include/septim/scene/Find.h` | timtim32, with Claude, session `tree-of-objects` | `scene/BEHAVIOUR.md` | None |
| `scene/src/Text.cpp` | timtim32, with Claude, session `tree-of-objects` | `scene/BEHAVIOUR.md`; the sum of a text is FNV-1a, of Fowler, Noll and Vo, in the public domain | None |
| `scene/src/Find.cpp` | timtim32, with Claude, session `tree-of-objects` | `scene/BEHAVIOUR.md` | None |
| `scene/src/Walk.h` | timtim32, with Claude, session `tree-of-objects` | `scene/BEHAVIOUR.md` | None |
| `scene/tests/Made.h` | timtim32, with Claude, session `tree-of-objects` | Own | None |
| `scene/tests/TestFind.cpp` | timtim32, with Claude, session `tree-of-objects` | Own; what it expects follows from `scene/BEHAVIOUR.md` | None |
| `scene/include/septim/scene/Copy.h` | timtim32, with Claude, session `tree-of-objects` | `scene/BEHAVIOUR.md` | None |
| `scene/src/Copy.cpp` | timtim32, with Claude, session `tree-of-objects` | `scene/BEHAVIOUR.md` | None |
| `scene/tests/TestCopy.cpp` | timtim32, with Claude, session `tree-of-objects` | Own; what it expects follows from `scene/BEHAVIOUR.md` | None |
| `scene/include/septim/scene/Sight.h` | timtim32, with Claude, session `tree-of-objects` | `scene/BEHAVIOUR.md` | None |
| `scene/src/Sight.cpp` | timtim32, with Claude, session `tree-of-objects` | `scene/BEHAVIOUR.md` | None |
| `scene/tests/TestSight.cpp` | timtim32, with Claude, session `tree-of-objects` | Own; what it expects follows from `scene/BEHAVIOUR.md` | None |
| `scene/tests/CountMemory.h` | timtim32, with Claude, session `tree-of-objects` | Own; after `faces/tests/CountMemory.h` | None |
| `scene/tests/CountMemory.cpp` | timtim32, with Claude, session `tree-of-objects` | Own; after `faces/tests/CountMemory.cpp` | None |
| `scene/tests/TestThing.cpp` | timtim32, with Claude, session `tree-of-objects` | Own; what it expects follows from `scene/BEHAVIOUR.md` | None |
| `scene/tools/SceneTime.cpp` | timtim32, with Claude, session `tree-of-objects` | Own | None |
| `archives/include/septim/archives/Archive.h` | timtim32, with Claude, session `room-files` | Own; the archive layout from UESP as in `tools/bsa.py`, and the game's archives; see `archives/FORMAT.md` | None |
| `archives/src/Archive.cpp` | timtim32, with Claude, session `room-files` | Own; the archive layout from UESP as in `tools/bsa.py`, and the game's archives; see `archives/FORMAT.md` | None |
| `archives/tests/Made.h` | timtim32, with Claude, session `room-files` | Own; the archive layout from UESP as in `tools/bsa.py`, and the game's archives; see `archives/FORMAT.md` | None |
| `archives/tests/TestArchives.cpp` | timtim32, with Claude, session `room-files` | Own | None |
| `records/include/septim/records/Records.h` | timtim32, with Claude, session `room-files` | Own; the game's main data file, and facts of the UESP wiki as a web search gave them; see `records/FORMAT.md` | None |
| `records/src/Records.cpp` | timtim32, with Claude, session `room-files` | Own; the game's main data file, and facts of the UESP wiki as a web search gave them; see `records/FORMAT.md` | None |
| `records/src/Walk.h` | timtim32, with Claude, session `room-files` | Own; the game's main data file, and facts of the UESP wiki as a web search gave them; see `records/FORMAT.md` | None |
| `records/src/Walk.cpp` | timtim32, with Claude, session `room-files` | Own; the game's main data file, and facts of the UESP wiki as a web search gave them; see `records/FORMAT.md` | None |
| `records/include/septim/records/Kinds.h` | timtim32, with Claude, session `room-files` | `records/BEHAVIOUR.md` and `records/FORMAT.md`, from a page of the describing side; the game's data files | None |
| `records/include/septim/records/LoadOrder.h` | timtim32, with Claude, session `room-files` | `records/BEHAVIOUR.md` and `records/FORMAT.md`, from a page of the describing side; the game's data files | None |
| `records/src/Fill.cpp` | timtim32, with Claude, session `room-files` | `records/BEHAVIOUR.md` and `records/FORMAT.md`, from a page of the describing side; the game's data files | None |
| `records/src/FormReader.cpp` | timtim32, with Claude, session `room-files` | `records/BEHAVIOUR.md` and `records/FORMAT.md`, from a page of the describing side; the game's data files | None |
| `records/src/Kinds.cpp` | timtim32, with Claude, session `room-files` | `records/BEHAVIOUR.md` and `records/FORMAT.md`, from a page of the describing side; the game's data files | None |
| `records/src/LoadOrder.cpp` | timtim32, with Claude, session `room-files` | `records/BEHAVIOUR.md` and `records/FORMAT.md`, from a page of the describing side; the game's data files | None |
| `records/src/Table.h` | timtim32, with Claude, session `room-files` | Own | None |
| `records/tests/Made.h` | timtim32, with Claude, session `room-files` | Own; the game's main data file, and facts of the UESP wiki as a web search gave them; see `records/FORMAT.md` | None |
| `records/tests/Mods.h` | timtim32, with Claude, session `room-files` | Own | None |
| `records/tests/TestKinds.cpp` | timtim32, with Claude, session `room-files` | Own; the cases in `records/BEHAVIOUR.md` | None |
| `records/tests/TestMods.cpp` | timtim32, with Claude, session `room-files` | Own; the cases in `records/BEHAVIOUR.md` | None |
| `records/tests/TestRecords.cpp` | timtim32, with Claude, session `room-files` | Own | None |
| `records/include/septim/records/Weather.h` | timtim32, with Claude, session `animation-things-and-movers` | `weather/BEHAVIOUR.md`, from a page of the describing side; the game's data files; see `records/FORMAT.md` | None |
| `records/src/Weather.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `weather/BEHAVIOUR.md`, from a page of the describing side; the game's data files; see `records/FORMAT.md` | None |
| `records/tests/TestWeather.cpp` | timtim32, with Claude, session `animation-things-and-movers` | Own | None |
| `state/include/septim/state/Rules.h` | timtim32, with Claude, session `room-files` | `state/BEHAVIOUR.md`, from a page of the describing side | None |
| `state/include/septim/state/Start.h` | timtim32, with Claude, session `room-files` | Own | None |
| `state/include/septim/state/State.h` | timtim32, with Claude, session `room-files` | `state/BEHAVIOUR.md`, from a page of the describing side | None |
| `state/src/Bags.cpp` | timtim32, with Claude, session `room-files` | `state/BEHAVIOUR.md`, from a page of the describing side | None |
| `state/src/Days.cpp` | timtim32, with Claude, session `room-files` | `state/BEHAVIOUR.md`, from a page of the describing side | None |
| `state/src/Rules.cpp` | timtim32, with Claude, session `room-files` | `state/BEHAVIOUR.md`, from a page of the describing side | None |
| `state/src/State.cpp` | timtim32, with Claude, session `room-files` | `state/BEHAVIOUR.md`, from a page of the describing side | None |
| `state/src/Saving.cpp` | timtim32, with Claude, session `room-files` | Own | None |
| `state/src/Table.h` | timtim32, with Claude, session `room-files` | Own | None |
| `state/tests/Anybody.h` | timtim32, with Claude, session `room-files` | Own | None |
| `state/tests/House.h` | timtim32, with Claude, session `room-files` | Own | None |
| `state/tests/TestBags.cpp` | timtim32, with Claude, session `room-files` | Own; the cases in `state/BEHAVIOUR.md` | None |
| `state/tests/TestRules.cpp` | timtim32, with Claude, session `room-files` | Own; the cases in `state/BEHAVIOUR.md` | None |
| `state/tests/TestSaves.cpp` | timtim32, with Claude, session `room-files` | Own; the cases in `state/BEHAVIOUR.md` | None |
| `state/tests/TestThings.cpp` | timtim32, with Claude, session `room-files` | Own; the cases in `state/BEHAVIOUR.md` | None |
| `pictures/include/septim/pictures/Format.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `pictures/BEHAVIOUR.md`; the public names of Vulkan | None |
| `pictures/include/septim/pictures/Picture.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `pictures/BEHAVIOUR.md` | None |
| `pictures/src/Format.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `pictures/BEHAVIOUR.md` | None |
| `pictures/src/Picture.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `pictures/BEHAVIOUR.md` | None |
| `pictures/src/Dds.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `pictures/BEHAVIOUR.md` | None |
| `pictures/src/Dds.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `pictures/BEHAVIOUR.md`; Microsoft's public pages on `DDS_HEADER`, `DDS_PIXELFORMAT` and `D3DFORMAT` | None |
| `pictures/tests/Made.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; Microsoft's public pages on `DDS_HEADER`, `DDS_PIXELFORMAT` and `D3DFORMAT` | None |
| `pictures/tests/TestDds.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; what it expects follows from `pictures/BEHAVIOUR.md` | None |
| `pictures/tools/PictureInfo.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; CRC-32 from RFC 1952; the numbers of `D3DFORMAT` | None |
| `pictures/tools/PicturesTime.cpp` | timtim32, with Claude, session `render-part` | Own | None |
| `pictures/include/septim/pictures/Points.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `pictures/BEHAVIOUR.md` | None |
| `pictures/src/Points.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `pictures/BEHAVIOUR.md` | None |
| `pictures/src/Rows.h` | timtim32, with Claude, session in `~/Projects/septim-parts`, then session `render-part` | `pictures/BEHAVIOUR.md` | None |
| `pictures/src/Rows.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `pictures/BEHAVIOUR.md`; Microsoft's public pages on the formats; IEEE 754 for numbers of 16 bits | None |
| `pictures/src/Dxt.h` | timtim32, with Claude, session in `~/Projects/septim-parts`, then session `render-part` | `pictures/BEHAVIOUR.md` | None |
| `pictures/src/Dxt.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts`, then session `render-part` | Microsoft's public pages on block compression (BC1, BC2, BC3); the packing is own, with principal component analysis and least squares from textbooks | None |
| `picture-store/include/septim/picture-store/Store.h` | timtim32, with Claude, session `render-part` | `picture-store/BEHAVIOUR.md` | None |
| `picture-store/src/Store.cpp` | timtim32, with Claude, session `render-part` | `picture-store/BEHAVIOUR.md` | None |
| `picture-store/tests/Table.h` | timtim32, with Claude, session `render-part` | Own; what it watches follows from `picture-store/BEHAVIOUR.md` | None |
| `picture-store/tests/TestStore.cpp` | timtim32, with Claude, session `render-part` | Own; what it expects follows from `picture-store/BEHAVIOUR.md` | None |
| `picture-store/tools/StoreReplay.cpp` | timtim32, with Claude, session `render-part` | Own; the layout of the recordings of the describing side | None |
| `numbers/include/septim/numbers/Numbers.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `numbers/BEHAVIOUR.md` | None |
| `numbers/src/Numbers.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `numbers/BEHAVIOUR.md` | None |
| `numbers/tests/TestNumbers.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; what it expects follows from `numbers/BEHAVIOUR.md` | None |
| `numbers/tools/NumbersCompare.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; the layout of the measurements of the describing side | None |
| `numbers/tools/NumbersTime.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own | None |
| `draws/include/septim/draws/Draws.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `draws/BEHAVIOUR.md` | None |
| `draws/src/Draws.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `draws/BEHAVIOUR.md` | None |
| `draws/tests/TestDraws.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; what it expects follows from `draws/BEHAVIOUR.md` | None |
| `draws/tools/DrawsCompare.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; reads the recordings of the describing side | None |
| `pictures/src/Levels.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `pictures/BEHAVIOUR.md` | None |
| `pictures/src/Levels.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts`, then session `render-part` | `pictures/BEHAVIOUR.md`; keeping the solid part the same is own | None |
| `pictures/src/Others.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `pictures/BEHAVIOUR.md` | None |
| `pictures/src/Others.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `pictures/BEHAVIOUR.md`; Microsoft's public pages on `BITMAPFILEHEADER` and `BITMAPINFOHEADER`; Truevision's public TGA specification 2.0 | None |
| `pictures/tests/TestPoints.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; what it expects follows from `pictures/BEHAVIOUR.md` and the public pages | None |
| `pictures/tests/TestLevels.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts`, then session `render-part` | Own; what it expects follows from `pictures/BEHAVIOUR.md` | None |
| `pictures/tests/TestOthers.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; what it expects follows from `pictures/BEHAVIOUR.md` | None |
| `shadows/include/septim/shadows/Shadows.h` | timtim32, with Claude, session `render-part` | `shadows/BEHAVIOUR.md` | None |
| `shadows/src/Shadows.cpp` | timtim32, with Claude, session `render-part` | `shadows/BEHAVIOUR.md` | None |
| `shadows/shaders/numbers.glsl` | timtim32, with Claude, session `render-part` | `shadows/BEHAVIOUR.md`; the public specification of GLSL | None |
| `shadows/shaders/solid.vert` | timtim32, with Claude, session `render-part` | `shadows/BEHAVIOUR.md`; the public specification of GLSL | None |
| `shadows/shaders/holes.vert` | timtim32, with Claude, session `render-part` | `shadows/BEHAVIOUR.md`; the public specification of GLSL | None |
| `shadows/shaders/body.vert` | timtim32, with Claude, session `render-part` | `shadows/BEHAVIOUR.md`; the public specification of GLSL | None |
| `shadows/shaders/body_holes.vert` | timtim32, with Claude, session `render-part` | `shadows/BEHAVIOUR.md`; the public specification of GLSL | None |
| `shadows/shaders/holes.frag` | timtim32, with Claude, session `render-part` | `shadows/BEHAVIOUR.md`; the public specification of GLSL | None |
| `shadows/tests/TestShadows.cpp` | timtim32, with Claude, session `render-part` | Own; what it expects follows from `shadows/BEHAVIOUR.md` | None |
| `shadows/tests/TestCard.cpp` | timtim32, with Claude, session `render-part` | Own; what it expects follows from `shadows/BEHAVIOUR.md` | None |
| `shadows/tests/Drawing.h` | timtim32, with Claude, session `render-part` | Own | None |
| `shadows/tools/ShadowsCase.cpp` | timtim32, with Claude, session `render-part` | Own; the layout of the recordings of the describing side | None |
| `shadows/tools/compare_cases.py` | timtim32, with Claude, session `render-part` | Own; calls the `compare.py` of the describing side, nothing copied from it | None |
| `shadows/include/septim/shadows/People.h` | timtim32, with Claude, session `drawing` | `shadows/BEHAVIOUR.md`, "The shadow of a person" | None |
| `shadows/src/People.cpp` | timtim32, with Claude, session `drawing` | `shadows/BEHAVIOUR.md`, "The shadow of a person", own | None |
| `shadows/shaders/person.vert` | timtim32, with Claude, session `drawing` | Own; the public specification of GLSL | None |
| `shadows/shaders/person.frag` | timtim32, with Claude, session `drawing` | `shadows/BEHAVIOUR.md`, "The shadow of a person", own; the public specification of GLSL | None |
| `shadows/shaders/veil.frag` | timtim32, with Claude, session `drawing` | `shadows/BEHAVIOUR.md`, "The shadow of a person"; the public specification of GLSL | None |
| `shadows/tests/PeopleScene.h` | timtim32, with Claude, session `drawing` | Own | None |
| `shadows/tests/TestPeople.cpp` | timtim32, with Claude, session `drawing` | Own; what it expects follows from `shadows/BEHAVIOUR.md`, "The shadow of a person" | None |
| `shadows/tests/TestPeopleCard.cpp` | timtim32, with Claude, session `drawing` | Own; what it expects follows from `shadows/BEHAVIOUR.md`, "The shadow of a person" | None |
| `shadows/tools/PeoplePicture.cpp` | timtim32, with Claude, session `drawing` | Own | None |
| `foliage/include/septim/foliage/Foliage.h` | timtim32, with Claude, session `tree-part`, then `render-part` | `foliage/BEHAVIOUR.md` | None |
| `foliage/src/Foliage.cpp` | timtim32, with Claude, session `tree-part` | `foliage/BEHAVIOUR.md`; `Rows` after `BoneRows` of `shadows` | None |
| `foliage/shaders/numbers.glsl` | timtim32, with Claude, session `tree-part` | `foliage/BEHAVIOUR.md`; the public specification of GLSL | None |
| `foliage/shaders/wind.glsl` | timtim32, with Claude, session `tree-part` | `foliage/BEHAVIOUR.md`; the own wind after `tree_wind.glsl`, which is Project Septim's own work and was given with the description to be used freely | None |
| `foliage/shaders/leaf.glsl` | timtim32, with Claude, session `tree-part` | `foliage/BEHAVIOUR.md`; the public specification of GLSL | None |
| `foliage/shaders/leaves_shadow.vert` | timtim32, with Claude, session `tree-part` | `foliage/BEHAVIOUR.md`; the public specification of GLSL | None |
| `foliage/shaders/leaves_shadow.frag` | timtim32, with Claude, session `tree-part` | `foliage/BEHAVIOUR.md`; the public specification of GLSL | None |
| `foliage/shaders/light.glsl` | timtim32, with Claude, session `tree-part` | `foliage/BEHAVIOUR.md`; the public specification of GLSL | None |
| `foliage/shaders/leaf_light.glsl` | timtim32, with Claude, session `tree-part` | `foliage/BEHAVIOUR.md`; after `leaf_light.glsl`, which is Project Septim's own work and was given with the description to be used freely | None |
| `foliage/shaders/openings.glsl` | timtim32, with Claude, session `tree-part` | Own | None |
| `foliage/shaders/leaves.vert` | timtim32, with Claude, session `tree-part` | `foliage/BEHAVIOUR.md`; the public specification of GLSL | None |
| `foliage/shaders/leaves.frag` | timtim32, with Claude, session `tree-part` | `foliage/BEHAVIOUR.md`; the public specification of GLSL | None |
| `foliage/shaders/bark.glsl` | timtim32, with Claude, session `tree-part` | `foliage/BEHAVIOUR.md`; the public specification of GLSL | None |
| `foliage/shaders/trunk.vert` | timtim32, with Claude, session `tree-part` | `foliage/BEHAVIOUR.md`; the public specification of GLSL | None |
| `foliage/shaders/trunk.frag` | timtim32, with Claude, session `tree-part`, then `render-part` | `foliage/BEHAVIOUR.md`; the public specification of GLSL | None |
| `foliage/shaders/trunk_shadow.vert` | timtim32, with Claude, session `tree-part` | `foliage/BEHAVIOUR.md`; the public specification of GLSL | None |
| `foliage/shaders/flat_numbers.glsl` | timtim32, with Claude, session `tree-part` | `foliage/BEHAVIOUR.md`; the public specification of GLSL | None |
| `foliage/shaders/far_tree.vert` | timtim32, with Claude, session `tree-part` | `foliage/BEHAVIOUR.md`; the public specification of GLSL | None |
| `foliage/shaders/tree_card.vert` | timtim32, with Claude, session `tree-part` | `foliage/BEHAVIOUR.md`; the public specification of GLSL | None |
| `foliage/shaders/flat_tree.frag` | timtim32, with Claude, session `tree-part` | `foliage/BEHAVIOUR.md`; the public specification of GLSL | None |
| `foliage/tests/openings/openings.glsl` | timtim32, with Claude, session `tree-part` | Own | None |
| `foliage/tests/TestFoliage.cpp` | timtim32, with Claude, session `tree-part` | Own; what it expects follows from `foliage/BEHAVIOUR.md` | None |
| `foliage/tests/TestCard.cpp` | timtim32, with Claude, session `tree-part`, then `render-part` | Own; what it expects follows from `foliage/BEHAVIOUR.md` | None |
| `foliage/tests/TestFlat.cpp` | timtim32, with Claude, session `tree-part` | Own; what it expects follows from `foliage/BEHAVIOUR.md` | None |
| `foliage/tools/FoliageCase.cpp` | timtim32, with Claude, session `tree-part`, then `render-part` | Own, begun as `shadows/tools/ShadowsCase.cpp`; the layout of the recordings of the describing side | None |
| `foliage/tools/compare_cases.py` | timtim32, with Claude, session `tree-part`, then `render-part` | Own; calls the `compare.py` of the describing side, nothing copied from it | None |
| `things/include/septim/things/Things.h` | timtim32, with Claude, session `tree-part`, then `render-part` | `things/BEHAVIOUR.md` | None |
| `ground/BEHAVIOUR.md` | None |
| `things/shaders/numbers.glsl` | timtim32, with Claude, session `tree-part`, then `render-part` | `things/BEHAVIOUR.md`; the public specification of GLSL | None |
| `things/shaders/corner.glsl` | timtim32, with Claude, session `tree-part`, then `render-part` | `things/BEHAVIOUR.md`; the public specification of GLSL | None |
| `things/shaders/thing.vert` | timtim32, with Claude, session `tree-part` | `things/BEHAVIOUR.md`; the public specification of GLSL | None |
| `things/shaders/body.vert` | timtim32, with Claude, session `tree-part` | `things/BEHAVIOUR.md`; the public specification of GLSL | None |
| `things/shaders/thing.frag` | timtim32, with Claude, session `tree-part`, then `render-part` | `things/BEHAVIOUR.md`; the public specification of GLSL | None |
| `things/shaders/eye.glsl` | timtim32, with Claude, session `tree-part` | `things/BEHAVIOUR.md`; the public specification of GLSL | None |
| `things/shaders/mirror.vert` | timtim32, with Claude, session `tree-part` | `things/BEHAVIOUR.md`; the public specification of GLSL | None |
| `things/shaders/mirror.frag` | timtim32, with Claude, session `tree-part` | `things/BEHAVIOUR.md`; the public specification of GLSL | None |
| `things/shaders/openings.glsl` | timtim32, with Claude, session `tree-part` | Own | None |
| `things/tests/openings/openings.glsl` | timtim32, with Claude, session `tree-part` | Own | None |
| `things/tests/TestCard.cpp` | timtim32, with Claude, session `tree-part`, then `render-part` | Own; what it expects follows from `things/BEHAVIOUR.md` | None |
| `things/tools/ThingsCase.cpp` | timtim32, with Claude, session `tree-part`, then `render-part` | Own, begun as `foliage/tools/FoliageCase.cpp`; the layout of the recordings of the describing side | None |
| `things/tools/compare_cases.py` | timtim32, with Claude, session `tree-part`, then `render-part` | Own, begun as `foliage/tools/compare_cases.py`; calls the `compare.py` of the describing side, nothing copied from it | None |
| `ground/include/septim/ground/Ground.h` | timtim32, with Claude, session `tree-part`, then `render-part` | `ground/BEHAVIOUR.md`; begun as `things/include/septim/things/Things.h` | None |
| `ground/shaders/numbers.glsl` | timtim32, with Claude, session `tree-part`, then `render-part` | `ground/BEHAVIOUR.md`; the public specification of GLSL | None |
| `ground/shaders/pictures.glsl` | timtim32, with Claude, session `tree-part` | `ground/BEHAVIOUR.md`; the public specification of GLSL | None |
| `ground/shaders/ground.vert` | timtim32, with Claude, session `tree-part`, then `render-part` | `ground/BEHAVIOUR.md`; the public specification of GLSL | None |
| `ground/shaders/ground.frag` | timtim32, with Claude, session `tree-part`, then `render-part` | `ground/BEHAVIOUR.md`; the public specification of GLSL | None |
| `ground/shaders/hills.glsl` | timtim32, with Claude, session `tree-part` | `ground/BEHAVIOUR.md`; the public specification of GLSL | None |
| `ground/shaders/hills.vert` | timtim32, with Claude, session `tree-part` | `ground/BEHAVIOUR.md`; the public specification of GLSL | None |
| `ground/shaders/hills.frag` | timtim32, with Claude, session `tree-part` | `ground/BEHAVIOUR.md`; the public specification of GLSL | None |
| `ground/shaders/openings.glsl` | timtim32, with Claude, session `tree-part`, then `render-part` | Own, begun as `things/shaders/openings.glsl` | None |
| `ground/tests/openings/openings.glsl` | timtim32, with Claude, session `tree-part` | Own, begun as `things/tests/openings/openings.glsl` | None |
| `ground/tests/TestCard.cpp` | timtim32, with Claude, session `tree-part`, then `render-part` | Own; what it expects follows from `ground/BEHAVIOUR.md` | None |
| `ground/tools/GroundCase.cpp` | timtim32, with Claude, session `tree-part`, then `render-part` | Own, begun as `things/tools/ThingsCase.cpp`; the layout of the recordings of the describing side | None |
| `ground/tools/compare_cases.py` | timtim32, with Claude, session `tree-part`, then `render-part` | Own, begun as `things/tools/compare_cases.py`; calls the `compare.py` of the describing side, nothing copied from it | None |
| `ground/include/septim/ground/Grass.h` | timtim32, with Claude, session `tree-part`, then `render-part` | `ground/BEHAVIOUR.md`; how a turn is written as four numbers is common mathematics | None |
| `ground/shaders/grass_numbers.glsl` | timtim32, with Claude, session `tree-part`, then `render-part` | `ground/BEHAVIOUR.md`; the public specification of GLSL | None |
| `ground/shaders/grass_wind.glsl` | timtim32, with Claude, session `tree-part` | `ground/BEHAVIOUR.md`; the public specification of GLSL | None |
| `ground/shaders/grass.vert` | timtim32, with Claude, session `tree-part` | `ground/BEHAVIOUR.md`; the public specification of GLSL | None |
| `ground/shaders/grass.frag` | timtim32, with Claude, session `tree-part`, then `render-part` | `ground/BEHAVIOUR.md`; the public specification of GLSL | None |
| `ground/tests/TestGrass.cpp` | timtim32, with Claude, session `tree-part`, then `render-part` | Own; what it expects follows from `ground/BEHAVIOUR.md` | None |
| `ground/tools/GrassCase.cpp` | timtim32, with Claude, session `tree-part`, then `render-part` | Own; the layout of the recordings of the describing side | None |
| `ground/tools/compare_grass.py` | timtim32, with Claude, session `tree-part`, then `render-part` | Own, begun as `ground/tools/compare_cases.py`; calls the `compare.py` of the describing side, nothing copied from it | None |
| `sky/include/septim/sky/Sky.h` | timtim32, with Claude, session `render-part` | `sky/BEHAVIOUR.md` | None |
| `sky/src/Sky.cpp` | timtim32, with Claude, session `render-part` | `sky/BEHAVIOUR.md` | None |
| `sky/shaders/at_far_end.glsl` | timtim32, with Claude, session `render-part` | `sky/BEHAVIOUR.md`; the public specification of GLSL | None |
| `sky/shaders/far_end.glsl` | timtim32, with Claude, session `render-part` | `sky/BEHAVIOUR.md`; the public specification of GLSL | None |
| `sky/shaders/dome.vert` | timtim32, with Claude, session `render-part` | `sky/BEHAVIOUR.md`; the public specification of GLSL | None |
| `sky/shaders/dome.frag` | timtim32, with Claude, session `render-part` | `sky/BEHAVIOUR.md`; the public specification of GLSL | None |
| `sky/shaders/picture.glsl` | timtim32, with Claude, session `render-part` | `sky/BEHAVIOUR.md`; the public specification of GLSL | None |
| `sky/shaders/picture.vert` | timtim32, with Claude, session `render-part` | `sky/BEHAVIOUR.md`; the public specification of GLSL | None |
| `sky/shaders/picture.frag` | timtim32, with Claude, session `render-part` | `sky/BEHAVIOUR.md`; the public specification of GLSL | None |
| `sky/shaders/drops.vert` | timtim32, with Claude, session `render-part` | `sky/BEHAVIOUR.md`; the public specification of GLSL | None |
| `sky/shaders/drops.frag` | timtim32, with Claude, session `render-part` | `sky/BEHAVIOUR.md`; the public specification of GLSL | None |
| `sky/shaders/openings.glsl` | timtim32, with Claude, session `render-part` | Own | None |
| `sky/tests/openings/openings.glsl` | timtim32, with Claude, session `render-part` | Own | None |
| `sky/tests/TestSky.cpp` | timtim32, with Claude, session `render-part` | Own; what it expects follows from `sky/BEHAVIOUR.md` | None |
| `sky/tests/TestCard.cpp` | timtim32, with Claude, session `render-part` | Own, begun as `foliage/tests/TestCard.cpp`; what it expects follows from `sky/BEHAVIOUR.md` | None |
| `sky/tools/SkyCase.cpp` | timtim32, with Claude, session `render-part` | Own, begun as `foliage/tools/FoliageCase.cpp`; the layout of the recordings of the describing side | None |
| `sky/tools/compare_cases.py` | timtim32, with Claude, session `render-part` | Own, begun as `foliage/tools/compare_cases.py`; calls the `compare.py` of the describing side, nothing copied from it | None |
| `after-effects/include/septim/after_effects/AfterEffects.h` | timtim32, with Claude, session `render-part` | `after-effects/BEHAVIOUR.md` | None |
| `after-effects/src/AfterEffects.cpp` | timtim32, with Claude, session `render-part` | `after-effects/BEHAVIOUR.md` | None |
| `after-effects/shaders/night_sight.frag` | timtim32, with Claude, session `render-part` | `after-effects/BEHAVIOUR.md`; the public specification of GLSL | None |
| `after-effects/shaders/smaller.frag` | timtim32, with Claude, session `render-part` | `after-effects/BEHAVIOUR.md`; the public specification of GLSL | None |
| `after-effects/shaders/average.frag` | timtim32, with Claude, session `render-part` | `after-effects/BEHAVIOUR.md`; the public specification of GLSL | None |
| `after-effects/shaders/brightness.frag` | timtim32, with Claude, session `render-part` | `after-effects/BEHAVIOUR.md`; the public specification of GLSL | None |
| `after-effects/shaders/bright_part.frag` | timtim32, with Claude, session `render-part` | `after-effects/BEHAVIOUR.md`; the public specification of GLSL | None |
| `after-effects/shaders/blur.frag` | timtim32, with Claude, session `render-part` | `after-effects/BEHAVIOUR.md`; the public specification of GLSL | None |
| `after-effects/shaders/older_glow.frag` | timtim32, with Claude, session `render-part` | `after-effects/BEHAVIOUR.md`; the public specification of GLSL | None |
| `after-effects/shaders/hit.frag` | timtim32, with Claude, session `render-part` | `after-effects/BEHAVIOUR.md`; the public specification of GLSL | None |
| `after-effects/shaders/menu.frag` | timtim32, with Claude, session `render-part` | `after-effects/BEHAVIOUR.md`; the public specification of GLSL | None |
| `after-effects/shaders/local_map.frag` | timtim32, with Claude, session `render-part` | `after-effects/BEHAVIOUR.md`; the public specification of GLSL | None |
| `after-effects/shaders/functions.glsl` | timtim32, with Claude, session `render-part` | `after-effects/BEHAVIOUR.md` | None |
| `after-effects/shaders/where.glsl` | timtim32, with Claude, session `render-part` | Own | None |
| `after-effects/shaders/mean.glsl` | timtim32, with Claude, session `render-part` | Own, taken out of `after-effects/shaders/smaller.frag`; the public specification of GLSL | None |
| `after-effects/shaders/whole.vert` | timtim32, with Claude, session `render-part` | Own | None |
| `after-effects/tests/TestAfterEffects.cpp` | timtim32, with Claude, session `render-part` | Own; what it expects follows from `after-effects/BEHAVIOUR.md` | None |
| `after-effects/tests/TestCard.cpp` | timtim32, with Claude, session `render-part` | Own, begun as `sky/tests/TestCard.cpp`; what it expects follows from `after-effects/BEHAVIOUR.md` | None |
| `after-effects/tests/Steps.h` | timtim32, with Claude, session `render-part` | Own | None |
| `after-effects/tools/AfterEffectsCase.cpp` | timtim32, with Claude, session `render-part` | Own, begun as `sky/tools/SkyCase.cpp`; the layout of the recordings of the describing side | None |
| `after-effects/tools/AfterEffectsRow.cpp` | timtim32, with Claude, session `render-part` | Own, begun as `common/tests/card/Card.cpp`; the public specification of Vulkan | None |
| `after-effects/tools/compare_cases.py` | timtim32, with Claude, session `render-part` | Own, begun as `sky/tools/compare_cases.py`; calls the `compare.py` of the describing side, nothing copied from it | None |
| `overlays/include/septim/overlays/Overlays.h` | timtim32, with Claude, session `render-part` | `overlays/BEHAVIOUR.md` | None |
| `overlays/shaders/small.glsl` | timtim32, with Claude, session `render-part` | `overlays/BEHAVIOUR.md`; the public specification of GLSL | None |
| `overlays/shaders/small.vert` | timtim32, with Claude, session `render-part` | `overlays/BEHAVIOUR.md`; the public specification of GLSL | None |
| `overlays/shaders/small.frag` | timtim32, with Claude, session `render-part` | `overlays/BEHAVIOUR.md`; the public specification of GLSL | None |
| `overlays/shaders/blood.glsl` | timtim32, with Claude, session `render-part` | `overlays/BEHAVIOUR.md`; the public specification of GLSL | None |
| `overlays/shaders/blood.vert` | timtim32, with Claude, session `render-part` | `overlays/BEHAVIOUR.md`; the public specification of GLSL | None |
| `overlays/shaders/blood.frag` | timtim32, with Claude, session `render-part` | `overlays/BEHAVIOUR.md`; the public specification of GLSL | None |
| `overlays/shaders/stain.glsl` | timtim32, with Claude, session `render-part` | `overlays/BEHAVIOUR.md`; the public specification of GLSL | None |
| `overlays/shaders/stains.frag` | timtim32, with Claude, session `render-part` | `overlays/BEHAVIOUR.md`; the public specification of GLSL | None |
| `overlays/shaders/glow.glsl` | timtim32, with Claude, session `render-part` | `overlays/BEHAVIOUR.md`; the public specification of GLSL | None |
| `overlays/shaders/glow.vert` | timtim32, with Claude, session `render-part` | `overlays/BEHAVIOUR.md`; goes as `things/shaders/thing.vert` and `body.vert` | None |
| `overlays/shaders/glow.frag` | timtim32, with Claude, session `render-part` | `overlays/BEHAVIOUR.md`; the public specification of GLSL | None |
| `overlays/shaders/mirror.frag` | timtim32, with Claude, session `render-part` | `overlays/BEHAVIOUR.md`; the public specification of GLSL | None |
| `overlays/shaders/bend.frag` | timtim32, with Claude, session `render-part` | `overlays/BEHAVIOUR.md`; the public specification of GLSL | None |
| `overlays/shaders/bent.vert` | timtim32, with Claude, session `render-part` | `overlays/BEHAVIOUR.md`; the public specification of GLSL | None |
| `overlays/shaders/bent.frag` | timtim32, with Claude, session `render-part` | `overlays/BEHAVIOUR.md`; the public specification of GLSL | None |
| `overlays/shaders/over.glsl` | timtim32, with Claude, session `render-part` | What `things/shaders/corner.glsl` gives | None |
| `overlays/shaders/openings.glsl` | timtim32, with Claude, session `render-part` | Own | None |
| `overlays/tests/openings/openings.glsl` | timtim32, with Claude, session `render-part` | Own | None |
| `overlays/tests/nothing.frag` | timtim32, with Claude, session `render-part` | Own | None |
| `overlays/tests/TestCard.cpp` | timtim32, with Claude, session `render-part` | Own, begun as `sky/tests/TestCard.cpp`; what it expects follows from `overlays/BEHAVIOUR.md` | None |
| `overlays/tools/OverlaysCase.cpp` | timtim32, with Claude, session `render-part` | Own, begun as `sky/tools/SkyCase.cpp`; the layout of the recordings of the describing side | None |
| `overlays/tools/compare_cases.py` | timtim32, with Claude, session `render-part` | Own, begun as `sky/tools/compare_cases.py`; calls the `compare.py` of the describing side, nothing copied from it | None |
| `walking/include/septim/walking/Person.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `walking/BEHAVIOUR.md`; calls Jolt Physics (MIT), nothing copied from it | None |
| `bodies/BEHAVIOUR.md` | timtim32, with Claude, 2026-12-24: the builder, after a description by the describing side | That description, which rests on measurements in the running game and on the model files of the game |
| `walking/src/Person.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `walking/BEHAVIOUR.md`; calls Jolt Physics (MIT), nothing copied from it. The numbers at the top were fitted to the measured tracks | None |
| `walking/src/Queries.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `walking/BEHAVIOUR.md`; calls Jolt Physics (MIT), nothing copied from it | None |
| `walking/src/Queries.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `walking/BEHAVIOUR.md`; calls Jolt Physics (MIT), nothing copied from it | None |
| `walking/src/Saving.cpp` | timtim32, with Claude, session `room-files` | Own; calls Jolt Physics (MIT), nothing copied from it | None |
| `walking/tools/Scene.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | The describing side's page about its files; calls Jolt Physics (MIT), nothing copied from it | None |
| `walking/tools/Scene.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | The describing side's page about its files; calls Jolt Physics (MIT), nothing copied from it | None |
| `walking/tools/Routes.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | The describing side's page about its files | None |
| `walking/tools/Wander.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own work; calls Jolt Physics (MIT), nothing copied from it | None |
| `walking/tools/Wander.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own work; calls Jolt Physics (MIT), nothing copied from it | None |
| `walking/tools/WanderMain.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own work; calls Jolt Physics (MIT), nothing copied from it | None |
| `walking/tools/Animals.h` | timtim32, with Claude, session `bodies-part` | The measured sizes and steps in `walking/BEHAVIOUR.md` | None |
| `walking/tools/compare.py` | timtim32, with Claude, session in `~/Projects/septim-parts` | The describing side's page about its files | None |
| `walking/tests/TestWalking.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `walking/BEHAVIOUR.md`; the places are made up | None |
| `walking/tests/TestExact.cpp` | timtim32, with Claude, session `room-files` | Own; the place is made up | None |
| `walking/tests/TestSizes.cpp` | timtim32, with Claude, session `bodies-part` | `walking/BEHAVIOUR.md`; the places are made up | None |
| `common/jolt/include/septim/jolt/Start.h` | timtim32, with Claude (session `bodies-part`) | Own; calls Jolt Physics (MIT), nothing copied from it | None |
| `common/jolt/src/Start.cpp` | timtim32, with Claude (session `bodies-part`) | Own; calls Jolt Physics (MIT), nothing copied from it | None |
| `common/jolt/tests/TestTogether.cpp` | timtim32, with Claude (session `bodies-part`) | Own; calls Jolt Physics (MIT), nothing copied from it | None |
| `common/tools/comparing.py` | timtim32, with Claude, session `render-part` | Own, begun as what the `compare_cases.py` of the parts had in common | None |
| `common/tools/crowns.py` | timtim32, with Claude, session `render-part` | Own, begun in `ground`; `ground/BEHAVIOUR.md`; calls the `compare.py` of the describing side, nothing copied from it | None |
| `common/tools/compare_crowns.py` | timtim32, with Claude, session `render-part` | Own; the layout of the points of the describing side | None |
| `bodies/include/septim/bodies/Shape.h` | timtim32, with Claude (session `bodies-part`) | The describing side's page on loose things, and `bodies/BEHAVIOUR.md` | None |
| `bodies/include/septim/bodies/Joint.h` | timtim32, with Claude (session `bodies-part`) | The describing side's page on loose things: what the joints of the files allow | None |
| `bodies/include/septim/bodies/World.h` | timtim32, with Claude (session `bodies-part`) | The describing side's page on loose things, and `bodies/BEHAVIOUR.md` | None |
| `bodies/src/Convert.h` | timtim32, with Claude (session `bodies-part`) | Own; calls Jolt Physics (MIT), nothing copied from it | None |
| `bodies/src/Shape.cpp` | timtim32, with Claude (session `bodies-part`) | The describing side's page on loose things; calls Jolt Physics (MIT), nothing copied from it | None |
| `bodies/src/Sticking.cpp` | timtim32, with Claude (session `bodies-part`) | The describing side's chapter on arrows; calls Jolt Physics (MIT), nothing copied from it | None |
| `bodies/src/Rounding.h` | timtim32, with Claude (session `bodies-part`) | The describing side's answer that the rounding of triangles counts; calls Jolt Physics (MIT), nothing copied from it | None |
| `bodies/src/Seams.cpp` | timtim32, with Claude (session `bodies-roll-over-seam`) | The describing side's page on a roll that trips over a seam; the rule is own; calls Jolt Physics (MIT), nothing copied from it | None |
| `bodies/src/Looking.cpp` | timtim32, with Claude (session `bodies-part`) | Own; calls Jolt Physics (MIT), nothing copied from it | None |
| `bodies/src/Pulls.cpp` | timtim32, with Claude (session `bodies-part`) | The describing side's page on loose things: how hard a hand pulls; the soft spring is worked out by hand, calls Jolt Physics (MIT), nothing copied from it | None |
| `bodies/src/Saving.h` | timtim32, with Claude, session `room-files` | Own; calls Jolt Physics (MIT), nothing copied from it | None |
| `bodies/src/Saving.cpp` | timtim32, with Claude, session `room-files` | Own; calls Jolt Physics (MIT), nothing copied from it | None |
| `bodies/src/Blows.cpp` | timtim32, with Claude (session `bodies-roll-over-seam`) | The describing side's page on a roll that is pushed, and its measurements; the rule is own; calls Jolt Physics (MIT), nothing copied from it | None |
| `bodies/src/Bounces.cpp` | timtim32, with Claude (session `bodies-roll-over-seam`) | The describing side's page on two bounces that meet; the sums are own; calls Jolt Physics (MIT), nothing copied from it | None |
| `bodies/src/Joining.cpp` | timtim32, with Claude (session `bodies-part`) | The describing side's page on loose things; calls Jolt Physics (MIT), nothing copied from it | None |
| `bodies/src/Turning.h` | timtim32, with Claude (session `bodies-part`) | The describing side's page on loose things: how far joints turn, and how they give | None |
| `bodies/src/Turning.cpp` | timtim32, with Claude (session `bodies-part`) | The same page; the turns are worked out by hand and checked against the measured poses. What holds the point and the axis follows the sums of `PointConstraintPart.h` and `HingeRotationConstraintPart.h` of Jolt Physics (MIT, by Jorrit Rouwe), written anew; its notice is in `licenses/JoltPhysics.txt` | None |
| `bodies/src/Touching.h` | timtim32, with Claude (session `bodies-part`) | Own; calls Jolt Physics (MIT), nothing copied from it | None |
| `bodies/src/Touching.cpp` | timtim32, with Claude (session `bodies-part`) | Own; calls Jolt Physics (MIT), nothing copied from it | None |
| `bodies/src/Inside.h` | timtim32, with Claude (session `bodies-part`) | The describing side's page on loose things; calls Jolt Physics (MIT), nothing copied from it. The numbers at the top were tried out against the measured cases | None |
| `bodies/src/World.cpp` | timtim32, with Claude (session `bodies-part`) | The describing side's page on loose things; calls Jolt Physics (MIT), nothing copied from it | None |
| `bodies/tools/Scene.h` | timtim32, with Claude (session `bodies-part`) | The describing side's page about its files | None |
| `bodies/tools/Scene.cpp` | timtim32, with Claude (session `bodies-part`) | The describing side's page about its files | None |
| `bodies/tools/Shots.cpp` | timtim32, with Claude (session `bodies-part`) | The describing side's chapter on arrows, and how its files are laid out | None |
| `bodies/tools/Cases.cpp` | timtim32, with Claude (session `bodies-part`) | The describing side's page about its files | None |
| `bodies/tools/compare.py` | timtim32, with Claude (session `bodies-part`) | The describing side's page about its files | None |
| `bodies/tools/far.py` | timtim32, with Claude (session `bodies-part`) | The describing side's page about its files | None |
| `bodies/tests/Places.h` | timtim32, with Claude (session `bodies-part`) | Own; the places are made up | None |
| `bodies/tests/Man.h` | timtim32, with Claude (session `bodies-part`) | Own; the man is made up | None |
| `bodies/tests/TestArrows.cpp` | timtim32, with Claude (session `bodies-part`) | Own; the size, weight and speeds of an arrow are those of the describing side's chapter | None |
| `bodies/tests/Cost.cpp` | timtim32, with Claude (session `bodies-part`) | Own; the rooms are made up, with as many things as the fullest ones of the describing side's page | None |
| `bodies/tests/TestShapes.cpp` | timtim32, with Claude (session `bodies-part`) | Own; the shapes are made up | None |
| `bodies/tests/TestBlows.cpp` | timtim32, with Claude (session `bodies-roll-over-seam`) | The describing side's page on a roll that is pushed: the roll, the pushes and the limits; the other places are made up | None |
| `bodies/tests/TestBounces.cpp` | timtim32, with Claude (session `bodies-roll-over-seam`) | The describing side's page on two bounces that meet: the ball, the floor, the speeds and the limits | None |
| `bodies/tests/TestSeams.cpp` | timtim32, with Claude (session `bodies-roll-over-seam`) | The describing side's page on a roll that trips over a seam: the roll, the floor and the ten starts; the other places are made up | None |
| `bodies/tests/TestWorld.cpp` | timtim32, with Claude (session `bodies-part`) | `bodies/BEHAVIOUR.md`; the places are made up | None |
| `bodies/tests/TestThrows.cpp` | timtim32, with Claude (session `bodies-part`) | `bodies/BEHAVIOUR.md`; the places are made up | None |
| `bodies/tests/TestPeople.cpp` | timtim32, with Claude (session `bodies-part`) | `bodies/BEHAVIOUR.md`; the places are made up | None |
| `bodies/tests/TestFar.cpp` | timtim32, with Claude (session `bodies-part`) | `bodies/BEHAVIOUR.md`; the places are made up | None |
| `bodies/tests/TestTraps.cpp` | timtim32, with Claude (session `bodies-part`) | `bodies/BEHAVIOUR.md`; the places are made up | None |
| `bodies/tests/TestPulls.cpp` | timtim32, with Claude (session `bodies-part`) | `bodies/BEHAVIOUR.md`; the places are made up | None |
| `bodies/tests/TestSaves.cpp` | timtim32, with Claude (session `bodies-part`) | `bodies/BEHAVIOUR.md`; the places are made up | None |
| `bodies/tests/TestExact.cpp` | timtim32, with Claude, session `room-files` | Own; the places are made up | None |
| `bodies/tests/TestJoints.cpp` | timtim32, with Claude (session `bodies-part`) | `bodies/BEHAVIOUR.md`; the man and the chains are made up | None |
| `bodies/tests/TestTouches.cpp` | timtim32, with Claude (session `bodies-part`) | `bodies/BEHAVIOUR.md`; the places are made up | None |
| `water/include/septim/water/Water.h` | timtim32, with Claude, session `bodies-part`, then `render-part` | `water/BEHAVIOUR.md` | None |
| `water/src/Water.cpp` | timtim32, with Claude, session `bodies-part`, then `render-part` | `water/BEHAVIOUR.md`; Jerry Tessendorf, *Simulating Ocean Water* (the formula of Phillips); SplitMix64 of Sebastiano Vigna, public domain | None |
| `water/shaders/sheet.vert` | timtim32, with Claude, session `bodies-part` | Own; the public specification of GLSL | None |
| `water/shaders/waves_across.frag` | timtim32, with Claude, session `bodies-part` | `water/BEHAVIOUR.md`; Jerry Tessendorf, *Simulating Ocean Water*; the public specification of GLSL | None |
| `water/shaders/waves.glsl` | timtim32, with Claude, session `bodies-part` | Own; the public specification of GLSL | None |
| `water/shaders/waves.frag` | timtim32, with Claude, session `bodies-part` | `water/BEHAVIOUR.md`; the public specification of GLSL | None |
| `water/shaders/leaning.glsl` | timtim32, with Claude, session `bodies-part`, then `render-part` | `water/BEHAVIOUR.md`; the public specification of GLSL | None |
| `water/shaders/rings_step.frag` | timtim32, with Claude, session `bodies-part`, then `render-part` | `water/BEHAVIOUR.md`; the public specification of GLSL | None |
| `water/shaders/rings.frag` | timtim32, with Claude, session `bodies-part` | `water/BEHAVIOUR.md`; the public specification of GLSL | None |
| `water/tests/Making.h` | timtim32, with Claude, session `bodies-part`, then `render-part` | Own | None |
| `water/tests/TestWater.cpp` | timtim32, with Claude, session `bodies-part`, then `render-part` | Own; what it expects follows from `water/BEHAVIOUR.md` | None |
| `water/tests/TestCard.cpp` | timtim32, with Claude, session `bodies-part`, then `render-part` | Own; what it expects follows from `water/BEHAVIOUR.md` | None |
| `water/tools/WaterWaves.cpp` | timtim32, with Claude, session `bodies-part`, then `render-part` | Own | None |
| `water/tools/compare_waves.py` | timtim32, with Claude, session `bodies-part`, then `render-part` | Own; calls the `compare.py` of the describing side, nothing copied from it | None |
| `water/include/septim/water/Surface.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `water/SURFACE.md` | None |
| `water/shaders/surface_numbers.glsl` | timtim32, with Claude, session in `~/Projects/septim-parts` | `water/SURFACE.md`; the public specification of GLSL | None |
| `water/shaders/surface.vert` | timtim32, with Claude, session in `~/Projects/septim-parts` | `water/SURFACE.md`; the public specification of GLSL | None |
| `water/shaders/surface.frag` | timtim32, with Claude, session in `~/Projects/septim-parts` | `water/SURFACE.md`; the public specification of GLSL. The rules were found by trying them against the describing side's single points | None |
| `water/shaders/openings.glsl` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own | None |
| `water/tests/openings/openings.glsl` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own | None |
| `water/tests/TestSurface.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own; what it expects follows from `water/SURFACE.md` | None |
| `water/tests/TestSurfaceCard.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own, its beginning as in `things/tests/TestCard.cpp`; what it expects follows from the tables of the describing side's page | None |
| `water/tools/SurfaceCase.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own, begun as `things/tools/ThingsCase.cpp`; the layout of the recordings of the describing side | None |
| `water/tools/compare_surface.py` | timtim32, with Claude, session in `~/Projects/septim-parts`, then `render-part` | Own, begun as `things/tools/compare_cases.py`; calls the `compare.py` of the describing side, nothing copied from it | None |
| `faces/include/septim/faces/Files.h` | timtim32, with Claude, session `tree-part` | `faces/BEHAVIOUR.md` | None |
| `faces/include/septim/faces/Sums.h` | timtim32, with Claude, session `tree-part` | `faces/BEHAVIOUR.md` | None |
| `faces/src/Bytes.h` | timtim32, with Claude, session `tree-part` | `faces/BEHAVIOUR.md`; own | None |
| `faces/src/Files.cpp` | timtim32, with Claude, session `tree-part` | `faces/BEHAVIOUR.md` | None |
| `faces/src/Sums.cpp` | timtim32, with Claude, session `tree-part` | `faces/BEHAVIOUR.md`; the chance numbers after Box and Muller, from textbooks | None |
| `faces/tests/CaseFiles.h` | timtim32, with Claude, session `tree-part` | Own; the layout of the cases of the describing side | None |
| `faces/tests/CountMemory.h` | timtim32, with Claude, session `tree-part` | Own | None |
| `faces/tests/CountMemory.cpp` | timtim32, with Claude, session `tree-part` | Own; after `particles/tests/CountMemory.cpp` | None |
| `faces/tests/TestCases.cpp` | timtim32, with Claude, session `tree-part` | Own; what it expects stands in the cases of the describing side | None |
| `faces/tests/TestDamage.cpp` | timtim32, with Claude, session `tree-part` | Own | None |
| `faces/tests/TestFaces.cpp` | timtim32, with Claude, session `tree-part` | Own; what it expects follows from `faces/BEHAVIOUR.md` | None |
| `faces/tools/FacesCompare.cpp` | timtim32, with Claude, session `tree-part` | Own; SHA-256 after FIPS 180-4; the layout of the measurements of the describing side | None |
| `controls/include/septim/controls/Actions.h` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md` | None |
| `controls/include/septim/controls/Choose.h` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md` | None |
| `controls/include/septim/controls/Controls.h` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md` | None |
| `controls/include/septim/controls/Holds.h` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md` | None |
| `controls/include/septim/controls/Look.h` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md` | None |
| `controls/include/septim/controls/Pads.h` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md` | None |
| `controls/include/septim/controls/Settings.h` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md` | None |
| `controls/include/septim/controls/Strokes.h` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md` | None |
| `controls/include/septim/controls/Walk.h` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md` | None |
| `controls/include/septim/controls/When.h` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md` | None |
| `controls/src/Actions.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md` | None |
| `controls/src/Choose.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md` | None |
| `controls/src/Controls.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md` | None |
| `controls/src/Holds.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md` | None |
| `controls/src/Look.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md` | None |
| `controls/src/Pads.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md` | None |
| `controls/src/Settings.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md` | None |
| `controls/src/Strokes.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md` | None |
| `controls/src/Sums.h` | timtim32, with Claude, session `animation-things-and-movers` | Own | None |
| `controls/src/Walk.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md` | None |
| `controls/src/When.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md` | None |
| `controls/tests/Made.h` | timtim32, with Claude, session `animation-things-and-movers` | Own | None |
| `controls/tests/TestControls.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md`, own | None |
| `controls/tests/TestHolds.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md`, own | None |
| `controls/tests/TestLayout.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md`, own | None |
| `controls/tests/TestLook.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md`, own | None |
| `controls/tests/TestStrange.cpp` | timtim32, with Claude, session `animation-things-and-movers` | Own | None |
| `controls/tests/TestStrokes.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md`, own | None |
| `controls/tests/TestWalk.cpp` | timtim32, with Claude, session `animation-things-and-movers` | `controls/BEHAVIOUR.md`, own | None |
| `terrain/include/septim/terrain/Terrain.h` | timtim32, with Claude, session `room-files` | The page of the describing side about the ground, 27 December 2026 | None |
| `terrain/include/septim/terrain/Around.h` | timtim32, with Claude, session `room-files` | The page of the describing side about the ground, 27 December 2026 | None |
| `terrain/src/Terrain.cpp` | timtim32, with Claude, session `room-files` | The page of the describing side about the ground, 27 December 2026 | None |
| `terrain/src/Around.cpp` | timtim32, with Claude, session `room-files` | The page of the describing side about the ground, 27 December 2026; own | None |
| `terrain/tests/TestTerrain.cpp` | timtim32, with Claude, session `room-files` | Own; the numbers are those of `terrain/BEHAVIOUR.md` and of that page | None |
| `terrain/tests/TestAround.cpp` | timtim32, with Claude, session `room-files` | Own; the numbers are those of `terrain/BEHAVIOUR.md` | None |

**ByroRedux and the tree files.** `trees/` rests on the notes and the tag table in `crates/spt` of
[ByroRedux](https://github.com/matiaszanolli/ByroRedux), as they were on 2026-11-18, commit
`9bbc76bc88a1bee7d68e27569f40b5f1b87b4d4a`. No code was copied; its licence is in `licenses/ByroRedux.txt`. From
2026-11-28 those notes also use the format notes of a project under the GPL, so nothing later was used. Before that was
noticed, the session had opened commit `869d93f9f1ef67ce6ff1453d1811e27454ef0dae` and seen its list of files, the
paragraphs that tell of that source, some lines a search found, and the names it gives to the tags 1000, 1006, 1014, 2000,
2001 and 2003. The names here come from the game's files or from the older notes; 2001 and 2003 have none, because the
files do not show what they are.

**A note that was not meant for the building side.** On 2026-12-23 at 15:57 the session `tree-reader-9de358` opened a note
of the describing side that said it was not for whoever builds the trees. The random numbers, the curves and the trunk were
finished by then: the first test with the right method is from 15:46. The code here is that of before the note. That
session wrote no more code for the trees; another one, which has not seen the note, goes on. What the note said is kept by
the describing side and not repeated here.

**niflib and the model files.** `models/` rests on what [niflib](https://github.com/niftools/niflib) (BSD, licence in
`licenses/niflib.txt`) says about the order and the size of the values in a block, at commit
`e29166183e23c3477fb7e08d4523dd111440947e`. No code was copied. Only its folders `include` and `src` were opened, not
`docsys`, and nothing of `nifxml`. Where the game's files say something else, they were followed; `models/FORMAT.md` lists
those places. A first draft, never committed, gave a few values names that niflib does not have. They came from no source
that could be named, so those values are called `raw` now.

## The describing side

The descriptions are written by people and sessions that do know the present program. They write no code for a part.
What could only be learned from the source of a replaced library is not passed on: it is measured, or it stays unknown.

| Page | Written by | Based on |
|---|---|---|
| `movie/BEHAVIOUR.md` | timtim32, with Claude, 2026-12-23 | Project Septim's program and the movie files of the game |
| `trees/MEASURED.md`, `trees/measured/` | timtim32, with Claude, 2026-12-23 | The present program as a closed box, with changed copies of tree files |
| `trees/BEHAVIOUR.md` | timtim32, with Claude, 2026-12-23 | Project Septim's program, and the tree files and records of the game |
| `models/BEHAVIOUR.md` | timtim32, with Claude, 2026-12-23 | Project Septim's program as a closed box and its behaviour, and the model files of the game |
| `animation/BEHAVIOUR.md`, `animation/tests/cases/` | The describing side, 2026-12-23 | The present program from outside, made-up tracks, and the animation and model files of the game; each line there says which |
| `animation/BEHAVIOUR.md` chapter 11 | The describing side, 2026-12-24 | New behaviour, thought up there; its numbers are measured on the present program from outside |
| `animation/BEHAVIOUR.md` chapters 12 and 13 | timtim32, with Claude, 2026-12-26: the builder, after two pages of the describing side | Those pages, which rest on the behaviour of the present program, recordings of it, and the model files of the game |
| `rules/BEHAVIOUR.md` | The describing side, 2026-12-27; the builder took over its chapters 1 to 6, and its answers of the same day | The present program, read, and measured for falling and swimming; the values of the settings as it wrote them out; the game's own files. Each line there says which |
| `weather/BEHAVIOUR.md` | The describing side, 2026-12-27; the builder took over its parts 1 to 8, without the tables made from the game's weathers, and its answers of the same day | The present program, read, and measured for a clear day, the change to rain and the moons; the values of the settings as it wrote them out; the game's own files; saves. Each line there says which |
| `terrain/BEHAVIOUR.md` | The builder, in own words after the page of the describing side about the ground, 2026-12-27 | That page, which rests on the present program, read, and measured for the ground that one walks on, and on the game's own files. Each line there says which |
| `particles/BEHAVIOUR.md`, `particles/measured/` | timtim32, with Claude, 2026-12-23 | Project Septim's program, the files of the game, and the present particles measured as a closed box |
| `geometry/BEHAVIOUR.md`, `geometry/tests/cases.json`, `geometry/tests/layouts.csv` | timtim32, with Claude, 2026-12-23 | Project Septim's program and its behaviour, and the model files of the game; the cases are made up |
| `core/BEHAVIOUR.md` | timtim32, with Claude, 2026-12-24: the builder, after a description by the describing side | That description, which rests on Project Septim's program and on answers of its functions |
| `core/LISTS.md` | timtim32, with Claude, 2026-12-24: the builder, after a description by the describing side | That description, which rests on the behaviour of Project Septim's program and on its lists used as a closed box |
| `core/SIGHT.md` | timtim32, with Claude, 2026-12-24: the builder, after a description by the describing side | That description, which rests on Project Septim's program and on answers of its functions |
| `core/BONES.md` | timtim32, with Claude, 2026-12-26: the builder, after a description by the describing side | That description, which rests on Project Septim's program, the model files of the game and recordings of the running game |
| `core/FILES.md` | timtim32, with Claude, 2026-12-24: the builder, after a description by the describing side | That description, which rests on the behaviour of Project Septim's program and on its files used as a closed box |
| `pictures/BEHAVIOUR.md` | timtim32, with Claude, 2026-12-23: the builder, after a description by the describing side | That description, which rests on Project Septim's program and the picture files of the game |
| `picture-store/BEHAVIOUR.md` | timtim32, with Claude, 2026-12-24: the builder, after a description by the describing side | That description, which rests on Project Septim's program and on recordings of the running game |
| `numbers/BEHAVIOUR.md` | timtim32, with Claude, 2026-12-24: the builder, after a description by the describing side | That description, which rests on Project Septim's program and on counting in the running game |
| `shadows/BEHAVIOUR.md` | timtim32, with Claude, 2026-12-24: the builder, after a description by the describing side | That description, which rests on Project Septim's program and on draws recorded in the running game |
| `shadows/BEHAVIOUR.md`, "The shadow of a person" | timtim32, with Claude, 2026-12-27: the builder, after a page of the describing side | That page, which rests on Project Septim's program, the files of the game and measurements in the running game |
| `foliage/BEHAVIOUR.md` | timtim32, with Claude, 2026-12-24: the builder, after a description by the describing side | That description, which rests on Project Septim's program and on draws recorded in the running game |
| `things/BEHAVIOUR.md` | timtim32, with Claude, 2026-12-24: the builder, after a description by the describing side | That description, which rests on Project Septim's program and on draws recorded in the running game |
| `sky/BEHAVIOUR.md` | timtim32, with Claude, 2026-12-24: the builder, after a description by the describing side | That description, which rests on Project Septim's program and on draws recorded in the running game |
| `after-effects/BEHAVIOUR.md` | timtim32, with Claude, 2026-12-24: the builder, after a description by the describing side | That description, which rests on Project Septim's program and on pictures recorded in the running game |
| `overlays/BEHAVIOUR.md` | timtim32, with Claude, 2026-12-24: the builder, after a description by the describing side | That description, which rests on Project Septim's program and on draws recorded in the running game |
| `walking/BEHAVIOUR.md` | timtim32, with Claude, 2026-12-24: the builder, after a description by the describing side | That description, which rests on measurements in the running game |
| `water/BEHAVIOUR.md` | timtim32, with Claude, session `bodies-part`, 2026-12-24, then `render-part`, 2026-12-25: the builder, after a description by the describing side, and a message of it with behaviour and numbers of the rings of who wades | That description, which rests on Project Septim's program, on pictures that the graphics card made and on the game's files |
| `water/SURFACE.md` | timtim32, with Claude, 2026-12-24: the builder, after a description by the describing side | That description, which rests on Project Septim's program and on draws recorded in the running game |
| `faces/BEHAVIOUR.md`, `faces/tests/cases/` | The describing side, 2026-12-24; the page shortened and filled in by the builder, session `tree-part` | Project Septim's program, its functions as a closed box, and the face files of the game; the files in `cases` are made up |
| `scene/BEHAVIOUR.md` | timtim32, with Claude, session `tree-of-objects`, 2026-12-26: the builder, after page 1 of a description by the describing side; the design is the builder's own | That description, which rests on Project Septim's program |
| `archives/BEHAVIOUR.md` | timtim32, with Claude, session `room-files`, 2026-12-27: the builder, from the order for this work; there is no description by the describing side | The order |
| `records/BEHAVIOUR.md` | timtim32, with Claude, session `room-files`, 2026-12-27: the builder, in its own words from the orders and from the page "Which file counts, and which record wins" of the describing side | The page: the game's files, measurements of the running game, and what is marked `[code]` there |
| `state/BEHAVIOUR.md` | timtim32, with Claude, session `room-files`, 2026-12-27: the builder, in its own words from the order and from the page "The state of things" of the describing side | The page: the game's files and saves, measurements of the running game, and what is marked `[code]` there |
| `controls/BEHAVIOUR.md` | The describing side, 2026-12-27; the builder took over its parts 1 to 9, and put in its answers of the same day | The present program, read and mostly not yet tried; the values of the settings as it wrote them out; the `ini` files of the game; what is marked as ours was thought up for this project. Each line there says which |
