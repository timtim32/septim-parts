# Damaged files

Mods bring files that are cut off, broken or odd. `damaged` tries what the readers of the parts do with them. It takes good
files, damages them by chance and lets a reader read them and use what comes out:

- a file is cut off;
- bits are turned, bytes go up or down a little;
- numbers become huge, below zero, or no number at all;
- pieces stand there twice, are gone, change places, become zeros or nonsense, or come from another file.

It asks of each reader:

- no crash, and no byte read outside the file: build it with the sanitizers for that, see below;
- an answer in time;
- no more memory held at one moment than some times the size of the file (`least` and `times` in the reader's `Try….cpp`),
  and no more than 1 GB for what is done with it afterwards;
- a file that is refused has a reason in words, and one that is read has none;
- what was read can be used, and gives numbers that are finite;
- a good file is read.

The good files are made by the makers of the parts' own tests; none comes from the game. The movies are made by the `ffmpeg`
program, so for that reader run the tests `movie_make` first.

| Reader | What it reads |
|---|---|
| `models` | `.nif`, every kind of block in 14 versions, with and without a search for blocks of an unknown kind. What is read all the same goes on to `moving-models` and is played |
| `pictures` | `.dds` in every format, `.bmp`, `.tga` |
| `faces` | `.egm`, `.egt`, `.tri`, `.ctl` |
| `animation` | No file: the part gets plain data. The tool has a form in bytes of its own for it, and damages that |
| `archives` | `.bsa`, and every file in it |
| `records` | `.esm`, with every room and what each thing in it is |
| `trees` | `.spt`, and the tree that grows from it |
| `movie` | `.avi`, because the program cannot make a `.bik`. The way through the part is the same; FFmpeg's own reader of `.bik` is only tried with `--file` |

`foliage` is not here: it reads no files.

## The short run

`ctest` runs it for each reader, so GitHub does for every pull request. The numbers are fixed: it tries the same files on
every computer.

## A long run by hand

    cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=RelWithDebInfo \
      -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer"
    cmake --build build-asan --target damaged
    ctest --test-dir build-asan -R movie_make
    build-asan/tools/damage/damaged --seconds 600 --start 2

| | |
|---|---|
| `--start N` | Another start number gives other damage; the same one gives the same. 1 if left out |
| `--first N` | Where to begin counting the tries |
| `--tries N` or `--seconds S` | How many tries for each reader, or how long |
| `--most S` | Seconds for one try, 30 if left out |
| `--only N` | One try alone. What goes wrong is printed as the arguments that do it again |
| `--keep FILE` | Writes the damaged file of the last try, to look at it |
| `--file FILE` | Damages this file and not those of the tests; for one reader, as often as you like. For files of a game you own, which stay on your computer |

`movie` also plays the file as the game does, with a clock and a sound output that are made up.

A new reader gets a `Try….cpp` with a `Reader`, a line in `Reader.h` and one in `Main.cpp`. What the tool finds gets a test in
the part itself, with a file as small as it can be.
