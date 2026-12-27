# State

What differs from the [records](../records), for each thing in the world by its number, also when its room is not in memory: where it lies, on or off, gone, whose it is, its lock, what
is in a chest, and what was made while playing. It draws nothing, stops nobody and knows no engine. It uses `records` and `common`, keeps no global state and starts no threads.

- [BEHAVIOUR.md](BEHAVIOUR.md): the rules, each with its source, and the cases to try them with.
- [QUESTIONS.md](QUESTIONS.md): what is open, with the choice that works now.

## Use

```cpp
#include "septim/state/State.h"

State state(records); // The records must stay as long as this.
std::vector<Now> things;
if (!state.InRoom(room, things, error)) // Records and state together: this is how they are now.
    return Log(error);

state.ComeBack(room, hour, wasSetBack, error);    // He comes. Before InRoom.
state.Ready(room, drawFromListsByLevel, error);   // Draws what chests hold, the first time.
state.PickUp(cup, PLAYER, Whose::Another, error); // Into his bag, stolen.
state.Give(PLAYER, chest, what, 3, State::ANY, Whose::His, error);
state.Leave(room, hour);

state.BeforeSave(hour, error);
state.Save(bytes);
Files files;                                      // Which files are missing now, and which are new.
if (!other.Load(bytes.data(), bytes.size(), files, error))
    Log(error);                                   // And nothing has changed.
```

- **Nothing changed costs nothing.** Only differences are kept. So a thing that nobody touched follows a mod, and one that is put back as its record says is forgotten again.
- **Every call gives false with a reason** when there is no such thing, room or count, and then nothing has changed.
- **The caller says** what hour it is, what level he has (`LevelNow`), what a list by level draws, and whether something is his or stolen.
- **Reading from several threads** is fine while nobody changes anything.
- **By the name of the file.** Inside, a number is the name of its file and the last six digits. Another order of files needs no work, and what belongs to a file that is not on waits for it: `Waiting()`.
- **The rules that were not tried in the running game** stand in `Rules.h` and `Rules.cpp`, or alone in one function: `Joins` and `Lay` for piles, `HowMany` for counts, `SetBack` in `Days.cpp` for what comes back.

## Checked

`game_files state` in [tools/files](../tools/files), with the main file and the ten official plug-ins:

- All 1,045,745 placed things in 35,565 rooms and lands: with nothing changed each is as its record says, asked in its room and alone. So is what 22,402 chests, persons and creatures
  have. 894 doors have a lock or an owner from their other side.
- 10,000 things changed by some 15,000 acts at random, twice with other ones: saved and loaded, every thing and every bag is the same to the last bit; the save is the same, byte for byte, when it went through a
  game with the plug-ins in the opposite order.
- In the tests: every table of the page, 40 rows of 300 acts in two rooms with two plug-ins, a save cut off at each byte and with each byte changed, and 20,000 saves with wrong bytes and a right checksum. All
  tests with the address checker of MSVC: nothing.

Time and memory, on a Windows PC that did other work too:

| | nothing changed | 10,000 things changed |
|---|---:|---:|
| Memory | 0 | 4.4 MB |
| All 35,565 rooms and lands (from the records alone: 4.1 to 4.2 s) | 4.2 to 4.3 s | 22 to 48 s |
| Save, load | | 5 to 9 ms each |
| Size of the save | | 370 to 390 kB |

With 10,000 things changed a room takes about 1 ms more than from its record, because `InRoom` walks all states to find what came from elsewhere. A list for each room would mend that; it is left for later.
