# The game's own files

`game_files` tries [archives](../../archives) and [records](../../records) on the files of a game you own, and says how long it took. `compare.py`
holds every file, form, room and thing that they give against a reader in Python that shares no code with them. Neither is a test: the tests need no
game. Nothing that they read or print belongs in this repository.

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
