# Origin of the files

One row per source file. "Contact" is any earlier contact of the author with the code that the part replaces.

| File | Written by | Sources | Contact |
|---|---|---|---|
| `common/tests/Check.h` | timtim32, with Claude | Project Septim's own test helper (`tests/Check.h`, MIT), made smaller | Not a replacement |
| `common/tests/Main.cpp` | timtim32, with Claude | Project Septim's own test helper (`tests/TestMain.cpp`, MIT), made smaller | Not a replacement |
| `common/tests/TestCheck.cpp` | timtim32, with Claude | Own | Not a replacement |
| `tools/check_origin.py` | timtim32, with Claude | Own | Not a replacement |
| `movie/include/septim/movie/Place.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md` | None |
| `movie/src/Place.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md` | None |
| `movie/tests/TestPlace.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md` | None |
| `movie/include/septim/movie/Movie.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md` | None |
| `movie/include/septim/movie/Source.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md`, own | None |
| `movie/src/SampleQueue.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own | None |
| `movie/src/Playback.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md`, own | None |
| `movie/src/Playback.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md`, own | None |
| `movie/src/Movie.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md`, own | None |
| `movie/tests/Fakes.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own | None |
| `movie/tests/TestPlayback.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md` | None |
| `movie/tests/TestMovie.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md` | None |
| `movie/include/septim/movie/OpenFile.h` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md` | None |
| `movie/src/FfmpegSource.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | `movie/BEHAVIOUR.md`, FFmpeg's public headers and API documentation, the nine movies of the game to try it on | None |
| `movie/tests/TestDecoder.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own, files made with the `ffmpeg` program | None |
| `movie/tools/PlayFiles.cpp` | timtim32, with Claude, session in `~/Projects/septim-parts` | Own, FFmpeg's public headers | None |

## The describing side

The descriptions are written by people and sessions that do know the present program. They write no code for a part.

| Page | Written by | Based on |
|---|---|---|
| `movie/BEHAVIOUR.md` | timtim32, with Claude, 2026-12-23 | Project Septim's program and the movie files of the game |
| `trees/BEHAVIOUR.md` | timtim32, with Claude, 2026-12-23 | Project Septim's program, and the tree files and records of the game |
