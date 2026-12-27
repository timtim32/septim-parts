# State

What differs from the start, for each thing in the world by its number, also when its room is not in memory: where it lies, on or off, gone, whose it is, its lock, what
is in a chest, and what was made while playing. It draws nothing, stops nobody and knows no engine. It uses `common` only, keeps no global state and starts no threads.

How everything is at the start it asks through a small interface, `Start` in [Start.h](include/septim/state/Start.h): one thing, one room, one kind, what a chest holds. With the part [records](../records) the file
[FromRecords.h](../tools/files/FromRecords.h) fills it; neither of the two parts knows the other.

- [BEHAVIOUR.md](BEHAVIOUR.md): the rules, each with its source, and the cases to try them with.
- [QUESTIONS.md](QUESTIONS.md): what is open, with the choice that works now.

## Use

```cpp
#include "FromRecords.h" // Or a Start of your own.
#include "septim/state/State.h"

const fromrecords::Start start(records); // This and the records must stay as long as the state.
State state(start, fromrecords::RulesOf(records));
std::vector<Now> things;
if (!state.InRoom(room, things, error)) // Start and state together: this is how they are now.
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

- **Nothing changed costs nothing.** Only differences are kept. So a thing that nobody touched follows a mod, and one that is put back as it was at the start is forgotten again.
- **Every call gives false with a reason** when there is no such thing, room or count, and then nothing has changed.
- **The caller says** what hour it is, what level he has (`LevelNow`), what a list by level draws, and whether something is his or stolen.
- **Reading from several threads** is fine while nobody changes anything.
- **By the name of the file.** Inside, a number is the name of its file and the last six digits. Another order of files needs no work, and what belongs to a file that is not on waits for it: `Waiting()`. `HisOwnWaiting()` says how many of those the player put down himself or has with him, so that a program can tell him.
- **The rules that were not tried in the running game** stand in `Rules.h` and `Rules.cpp`, or alone in one function: `Joins` and `Lay` for piles, `HowMany` for counts, `SetBack` in `Days.cpp` for what comes back.

## Checked

`game_files state` in [tools/files](../tools/files), with the main file and the ten official plug-ins:

- All 1,045,745 placed things in 35,565 rooms and lands: with nothing changed each is as its record says, asked in its room and alone. So is what 22,402 chests, persons and creatures
  have. 894 doors have a lock or an owner from their other side.
- 10,000 things changed by some 15,000 acts at random, twice with other ones: saved and loaded, every thing and every bag is the same to the last bit; the save is the same, byte for byte, when it went through a
  game with the plug-ins in the opposite order.
- In the tests: every table of the page, 40 rows of 300 acts in two rooms with two plug-ins, a save cut off at each byte and with each byte changed, and 20,000 saves with wrong bytes and a right checksum. All
  tests with the address checker of MSVC: nothing.

Time and memory, on a Windows PC. When it did much other work the times were two to six times as long:

| | nothing changed | 10,000 things changed |
|---|---:|---:|
| Memory | 0 | 3.9 MB |
| All 35,565 rooms and lands (from the records alone: 1.9 s) | 2.1 s | 8.1 s |
| Save, load | | 4 ms each |
| Size of the save | | 366 kB |

With 10,000 things changed a room takes about 0.2 ms more than with nothing changed, because `InRoom` walks all states to find what came from elsewhere. A list for each room would mend that; it is left for later.
