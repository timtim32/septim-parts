# The game's own files

`game_files` tries [archives](../../archives) and [records](../../records) on the files of a game you own, and says how long it took. `compare.py`
holds every file, form, room and thing that they give against a reader in Python that shares no code with them. Neither is a test: the tests need no
game. Nothing that they read or print belongs in this repository.

`moving_files` tries [moving-models](../../moving-models) on every model and animation in such archives, and counts what is taken and what is left out.
With `--names` it also says in which files.

    moving_files "<game>/Data/Oblivion - Meshes.bsa" "<game>/Data/Knights.bsa"
    game_files archive "<game>/Data/Oblivion - Meshes.bsa" 6
    game_files records "<game>/Data/Oblivion.esm" ShetcombeFarm "<game>/Data/Oblivion - Meshes.bsa"
    python3 -I tools/files/compare.py <build>/game_files archive "<game>/Data/Oblivion - Meshes.bsa"
    python3 -I tools/files/compare.py <build>/game_files things "<game>/Data/Oblivion.esm"
    python3 -I tools/files/compare.py <build>/game_files things "<game>/Data"
    python3 -I tools/files/compare.py <build>/game_files forms "<game>/Data"

`game_files forms "<game>/Data"` writes a line for each form that is there when the game has started, by number: number, kind, flags in hex, and the files
that have it, first to last, with tabs between them. With `--plugins Plugins.txt` in front only the files that this one names are on. `game_files kinds`
reads every form of every kind, and `game_files ask` measures how long answers take.

`game_files state "<game>/Data" 10000 1` holds the [state](../../state) of every thing against its record, changes 10,000 of them at random (1 is which row of chance), and saves and loads that, also with the plug-ins in
the opposite order. It takes some minutes, nearly all of it for holding things against each other.

`weather_files` tries [weather](../../weather), and the weathers, climates and regions of [records](../../records), on a data folder. `WeatherOf.h` holds the few lines that fill the one from the other: neither knows the other.

    weather_files read "<game>/Data"
    weather_files lands "<game>/Data"
    weather_files look "<game>/Data" 15F 38EEE 18
    weather_files days "<game>/Data" CA588 1000

`person_files` works out the numbers of the persons in a main file by their level, with [rules](../../rules), and holds them against the numbers that
the file has for them. With `--names` it says which ones are other ones.

    person_files "<game>/Data/Oblivion.esm"

`terrain_files` tries [terrain](../../terrain) on the ground of such a folder: the points of which the page of the describing side says the answer, and all cells outdoors, with how far the two ways to cut a square lie apart.
`TerrainOf.h` fills that part from [records](../../records).

    terrain_files page "<game>/Data"
    terrain_files count "<game>/Data"
