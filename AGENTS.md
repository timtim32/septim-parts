# Rules for building a part

For everyone who writes here, person or coding agent.

## Before you start

- **You may build a part only if you have not read the code it replaces.** That is the old library, and the code in
  Septim, viblivion or another project that calls it. Reading about one part does not stop you from building another.
- Have you read some of it after all? Say so in ORIGIN.md and leave the part to someone else.
- An agent session starts in this folder. It does not open a checkout of Project Septim or viblivion, on disk or online,
  and it uses no notes from sessions that did.

## What we aim for

A part keeps the feel of the game. What the player sees looks as good as in 2006 or better, and never worse; it need not be
the same picture. This freedom is there to make a part simpler to build: choose the simple way when it looks as good.
What the game's play depends on stays exact, and the part's `BEHAVIOUR.md` says what that is.

## What you may use

- The part's `BEHAVIOUR.md`, and measurements that come with it.
- Files of a game you own, to read and to try things with. They never go into this repository, and neither does anything
  made from them, such as meshes or pictures.
- Public documentation, and experiments of your own.
- Code under a licence that allows a release under MIT: MIT, BSD, zlib and the like. Keep its notice, and name it in
  ORIGIN.md and in `licenses/`. [SOURCES.md](SOURCES.md) lists the projects that were
  looked at, and which of their folders may be used.

Not allowed, not even to look something up: code under the GPL, code without a licence, vendor sources and SDKs with
their documentation, and the output of a decompiler.

## Is something unclear?

Do not go looking for it in the old code. Write the question in the part's `QUESTIONS.md`. The describing side answers by
making `BEHAVIOUR.md` clearer.

## Code

- C++17, for MSVC, GCC and Clang. No dependencies besides those the part's `BEHAVIOUR.md` names.
- One folder per part. A part may use `common`, and no other part unless this file says so.
  `overlays` may use `things`: it draws a thing once more, and that has to land on the same corners.
  `moving-models` may use `models`, `animation` and `core`: it turns the first into the second, so that those two do not
  have to know each other.
- No global state, no exceptions across the interface. A bad file gives an error, never a crash.
- Design for today: several threads, plain data, few allocations. Do not copy the shape of an old interface.
- Each part has tests that run without the game. A fact from a file format has its source in the notes beside it: `[code]`
  from the describing side, `[file]`, `[doc]`, `[measured]` or `[own]`.
- Each new source file gets a row in ORIGIN.md in the same commit; `tools/check_origin.py` checks it.

## Commits

- Small commits, in the order the work was done. The history of `main` is never rewritten: it shows how a part came
  about.
- Describe what changed and which source it rests on.
