# Archives

Finds a file in the game's archives (`.bsa`) by its name and gives its bytes. It uses `common/files` and nothing else, keeps no global state and
starts no threads.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [FORMAT.md](FORMAT.md): the layout of an archive, and where each fact comes from.
- [QUESTIONS.md](QUESTIONS.md): what is open.

## Use

```cpp
#include "septim/archives/Archive.h"
#include "septim/core/Files.h"

const core::DiskFile file("Oblivion - Meshes.bsa");
const files::Source source{file.Size(), [](const void* own, std::uint64_t from, void* to, std::size_t n)
                           { return static_cast<const core::DiskFile*>(own)->ReadAt(from, to, n); }, &file};
std::string error;
const std::unique_ptr<const archives::Archive> meshes = archives::Archive::Open(source, error);
std::vector<std::uint8_t> bytes;
if (const auto found = meshes->Find("Meshes/Clutter/Bowl.nif"))
    if (!meshes->Read(*found, bytes, error))
        Log(error);
```

- **The source is yours:** the part asks for bytes at a place and does not open files. It must live as long as the archive.
- **Several threads** may find and read at once in one open archive, if the source allows it; `ReadAt` of the core does.
- **Give the same `bytes` again,** and it keeps its memory.
- **Several archives with the same file:** the caller chooses. The game takes the first in its list, and a loose file only when it is newer than the archive `[measured]`.

## Checked

`game_files` and `compare.py` in [tools/files](../tools/files) do this with the files of a game you own.

- Every one of the 43,193 files in five archives of the game has the same size and checksum as with `tools/bsa.py`, which uses the zlib of
  Python.
- Made-up archives in the tests: cut off at every byte, and every byte changed. `damaged archives` made 7.7 million damaged ones, and 0.6 million
  with the address checker of MSVC: always an answer or a reason.
- Time on a Windows PC that did other work too, MSVC, with the files already in the memory of the system:

| | Files | Open | Memory when open | Read all, 1 thread | 6 threads |
|---|---|---|---|---|---|
| Oblivion - Meshes | 20,182, together 1,406 MB | 8.2 ms | 2.4 MB | 4.97 s | 0.96 s |
| Oblivion - Textures - Compressed | 18,040, together 2,069 MB | 8.1 ms | 2.3 MB | 8.28 s | 1.57 s |
| Knights | 4,810, together 186 MB | 2.4 ms | 1.3 MB | 0.20 s | 0.08 s |

Memory is that of the whole program.
