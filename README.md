# Septim parts

Engine parts for [Project Septim](https://github.com/timtim32/project-septim), a modern version of The Elder Scrolls IV:
Oblivion. Each part does the work of an old library of the game's engine, in new code made for today's computers.

Everything here can be used under the [MIT licence](LICENSE), in Septim or anywhere else.

| Part | What it does | State |
|---|---|---|
| [movie](movie) | Plays the game's movies | Used by the game |
| [trees](trees) | Reads tree files and grows the trees | Built, not yet used by the game |
| [models](models) | Reads model and animation files | Built: reads every file that the game accepts; not yet used by the game |
| [moving-models](moving-models) | Turns the animations in a model file into those that `animation` plays | Built: takes every one in the game's files; not yet used by the game |
| [archives](archives) | Finds a file in the game's archives and gives its bytes | Built: gives every file of five archives of the game; not yet used by the game |
| [records](records) | Reads the game's data files, lays plug-ins over the main one, and tells what every form says: rooms, lands, things, races, water and more | Started: every kind as bytes, the first kinds read; not yet used by the game |
| [state](state) | Keeps what differs from the start for each thing by its number: moved, taken, opened, put down, what is in a chest, what comes back after days; with saves that other files do not break | Works; not yet used by the game |
| [animation](animation) | Says where every bone is at a moment, with several animations at once | Built, not yet used by the game |
| [particles](particles) | Runs fire, smoke, sparks and other effects made of many small pictures | Built: every source and rule that the game has; not yet used by the game |
| [geometry](geometry) | Turns meshes into rows for the graphics card, and shares out buffers | Built, not yet used by the game |
| [core](core) | Points, matrices, turns and the other mathematics under everything, lists, files, and a lock and a signal for threads | Built, not yet used by the game |
| [scene](scene) | The tree of things that the game world hangs in: places, balls, children, names, copies and what a camera sees | Started: looks and lights are to come; not yet used by the game |
| [pictures](pictures) | Reads picture files and says where each level is | Built, not yet used by the game |
| [picture-store](picture-store) | The one book of all pictures on the graphics card: what to make, throw away or make smaller, and when | Built, not yet used by the game |
| [numbers](numbers) | Keeps the numbers that shaders read, and says which bytes are new | Built, not yet used by the game |
| [draws](draws) | Checks each draw as one complete order, and says what the graphics card must be told anew | Built, not yet used by the game |
| [shadows](shadows) | Shaders that draw shadow maps, and what feeds them; and the shadow of a person in the original look | Built: solid things, holes, bodies and people; leaves are in foliage; not yet used by the game |
| [foliage](foliage) | Shaders that draw trunks and leaves of trees, their shadows, and far trees that are one flat picture, and what feeds them | Built; not yet used by the game |
| [things](things) | Shaders that draw things and bodies in the picture, and what feeds them | Built: light, shine, lamps, glow, fog, holes and fading; not yet used by the game |
| [ground](ground) | Shaders that draw the ground, the hills far away and grass, and what feeds them | All layers in one draw, lamps, glow, far picture, fog, and grass with wind; not yet used by the game |
| [water](water) | Shaders that make the waves of water and the rings of rain and of who wades, and that draw the surface of water and lava, and what feeds them | Built, not yet used by the game |
| [sky](sky) | Shaders that draw the sky, rain and snow, and what feeds them | Built: dome, clouds, sun, moons, stars, glare, rain, snow and mist; not yet used by the game |
| [overlays](overlays) | Shaders that draw what lies over a thing or stands for one, and what feeds them | Built, not yet used by the game |
| [after-effects](after-effects) | The steps that the game lays over the finished picture, such as getting used to the light and the blur after a hit | Built, not yet used by the game |
| [walking](walking) | Moves persons through the world, on Jolt Physics | Built, not yet used by the game |
| [bodies](bodies) | Loose things that fall, slide and roll, on Jolt Physics | Started: loose bodies of every shape; not yet used by the game |
| [rules](rules) | The rules of a person: speed, values, skills, prices, hiding, liking and blows | Built from a page of which only falling and swimming are held against the running game; not yet used by the game |
| [weather](weather) | The clock, which weather it is, and the numbers it gives for sky, light, fog, rain and thunder | Built; a clear day, the change to rain and the moons are held against the running game, the rest is not; not yet used by the game |
| [terrain](terrain) | Answers for a point of the ground outdoors: which cell, how high, how steep, of what kind, and the water; and which cells live around who walks | Built; the way feet meet the ground is held against the running game, the rest is not; not yet used by the game |
| [faces](faces) | Reads the files of faces and works out the shape, the colour picture and the movements of a head | Built, not yet used by the game |
| [controls](controls) | From keys, mouse and pad to actions, turning and walking, and the lines of the `ini` for them | Built from a page of which only the settings are held against the running game; not yet used by the game |
| common | What more than one part needs, such as shaders for light and bones, unpacking, and the test helper | Started |

## How a part is made

1. Someone describes what the part must do, in words and numbers: its `BEHAVIOUR.md`.
2. Someone else builds it from that page alone, with tests. They have not read the library it replaces.
3. Septim takes over a fixed commit and compares the game before and after.

The rules are in [AGENTS.md](AGENTS.md), for people as well as for coding agents. [ORIGIN.md](ORIGIN.md) says of every
file who wrote it and with which sources.

## Build and test

You need CMake 3.21, a C++17 compiler (MSVC, GCC or Clang) and FFmpeg 5 or later, with its `ffmpeg` program for the
tests. `-DSEPTIM_MOVIE_FFMPEG=OFF` leaves out the only piece that needs FFmpeg.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure
    python3 -I tools/check_origin.py

The tests need no game and no graphics card. With Vulkan and `glslc` the shaders are tested too, on the card that is there. GitHub runs them on Linux and Windows; the run for macOS is started by hand.
One of the tests gives damaged files to every reader; [tools/damage](tools/damage) says how to do that for longer.

Not affiliated with Bethesda. The Elder Scrolls and Oblivion are trademarks of ZeniMax Media.
