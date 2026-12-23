# Other projects as a source

What someone who builds a part may read and use from other projects. A project that is not listed here is not a source;
ask first, in the part's `QUESTIONS.md`.

## ByroRedux

[ByroRedux](https://github.com/matiaszanolli/ByroRedux) is a new engine for these games, in Rust, under MIT. Looked at on
2026-12-23, at commit `869d93f9f1ef67ce6ff1453d1811e27454ef0dae`. It says itself that it is not a clean-room project as a
whole: some of its parts were checked against vendor source or against the games' programs. So not everything can be used.

| Folder | May a building side use it? | Why |
|---|---|---|
| `crates/spt` (tree files, growing trees) | Yes, code and notes | Its notes describe work from the files alone, and nothing in it points to vendor source |
| `crates/bink2`, `crates/binkaudio` | Yes, but not needed: we read movies with FFmpeg | Made under clean-room rules that they publish |
| `crates/physics` | Not yet: look again when that part starts | Nothing in it points to vendor source, but nobody has gone through it |
| `crates/nif`, `crates/core`, `crates/scripting`, `crates/plugin`, `crates/hkx` | No | Comments refer to vendor source or to the games' programs |
| `crates/renderer` | No | Refers to vendor source and to a GPL project |
| Everything else, `docs` and issues included | No | Not looked at |

Using something from it means: the file names ByroRedux and the commit, `ORIGIN.md` says so, and its licence text is in
`licenses/`.
