# Other projects as a source

What someone who builds a part may read and use from other projects. A project that is not listed here is not a source;
ask first, in the part's `QUESTIONS.md`.

## ByroRedux

[ByroRedux](https://github.com/matiaszanolli/ByroRedux) is a new engine for these games, in Rust, under MIT. Looked at on
2026-12-23, at commit `869d93f9f1ef67ce6ff1453d1811e27454ef0dae`, and for `crates/spt` also at an older one. It says itself that it is not a clean-room project as a
whole: some of its parts were checked against vendor source or against the games' programs. So not everything can be used.

| Folder | May a building side use it? | Why |
|---|---|---|
| `crates/spt` at commit `9bbc76bc88a1bee7d68e27569f40b5f1b87b4d4a` (2026-11-18): reading tree files | Yes, code and notes | Its notes describe work from the files alone, and nothing in it points to vendor source or GPL code |
| `crates/spt` in any later version, growing trees included | No | Since 2026-11-28 its names for the values in a file started from the notes of a GPL project. The authors copied no code or text, but our rules do not allow looking things up there |
| `crates/bink2`, `crates/binkaudio` | Yes, but not needed: we read movies with FFmpeg | Made under clean-room rules that they publish |
| `crates/physics` | Not yet: look again when that part starts | Nothing in it points to vendor source, but nobody has gone through it |
| `crates/nif`, `crates/core`, `crates/scripting`, `crates/plugin`, `crates/hkx` | No | Comments refer to vendor source or to the games' programs |
| `crates/renderer` | No | Refers to vendor source and to a GPL project |
| Everything else, `docs` and issues included | No | Not looked at |

Using something from it means: the file names ByroRedux and the commit, `ORIGIN.md` says so, and its licence text is in
`licenses/`.

## niflib

[niflib](https://github.com/niftools/niflib) is a library that reads and writes model files for many games, in C++, under
the BSD licence with three clauses. Looked at on 2026-12-23, at commit `e29166183e23c3477fb7e08d4523dd111440947e`. No sign
of vendor source or GPL code was found in it.

| Folder | May a building side use it? | Why |
|---|---|---|
| `include`, `src` at that commit | Yes, code and notes | Released under BSD by its authors. Much of it was generated from their own description of the format |
| `docsys` | No | It works with that description, which the project keeps elsewhere, now under the GPL |
| `qhull`, `NvTriStrip`, `TriStripper` | No | Code of others, with licences of their own, and not needed |
| The project's `nifxml` with `nif.xml`, and NifSkope | No | GPL or not looked at |

Using something from it means the same as above, with its notice in `licenses/niflib.txt`.

## Jolt Physics

[Jolt Physics](https://github.com/jrouwe/JoltPhysics) finds out what bodies touch and moves them, in C++, under the MIT licence. Used at
commit `cf702b3f421e90f82c8310b0d1691bbc30db87b5`.

| Folder | May a building side use it? | Why |
|---|---|---|
| `Jolt` | Yes: `walking` and `bodies` are built on it | MIT |
| Everything else | Not needed | Not looked at |

No code of it is in this repository, but `bodies/src/Turning.cpp` follows the sums of two of its files, which it names. Its notice is in `licenses/JoltPhysics.txt`, and whoever hands out a program with it must hand that on.
