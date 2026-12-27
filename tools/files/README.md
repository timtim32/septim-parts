# The game's own files

`game_files` tries [archives](../../archives) and [records](../../records) on the files of a game you own, and says how long it took. `compare.py`
holds every file, room and thing that they give against a reader in Python that shares no code with them. Neither is a test: the tests need no
game. Nothing that they read or print belongs in this repository.

    game_files archive "<game>/Data/Oblivion - Meshes.bsa" 6
    game_files records "<game>/Data/Oblivion.esm" ShetcombeFarm "<game>/Data/Oblivion - Meshes.bsa"
    python3 -I tools/files/compare.py <build>/game_files archive "<game>/Data/Oblivion - Meshes.bsa"
    python3 -I tools/files/compare.py <build>/game_files things "<game>/Data/Oblivion.esm"
