# Records

Reads all data files of a player, the main one (`.esm`) and the plug-ins (`.esp`), and lays them over each other as the game does: which form a
number is, what it says, which files have it, which rooms and lands there are and what lies in one. It uses `common/files` and nothing else,
keeps no global state and starts no threads.

- [BEHAVIOUR.md](BEHAVIOUR.md): which file counts, which record wins, and the cases to try it with.
- [FORMAT.md](FORMAT.md): the layout, and where each fact comes from.
- [QUESTIONS.md](QUESTIONS.md): what is open.

**Started:** every kind can be asked as bytes. What the bytes mean is there for rooms and lands, things and their bases, and `GMST`, `GLOB`, `RACE`, `CLAS`, `SKIL`, `BSGN`,
`LTEX`, `LAND`, `WATR` and `WRLD`.

## Use

```cpp
#include "septim/records/Kinds.h"
#include "septim/records/LoadOrder.h"
#include "septim/records/Records.h"

std::vector<DataFile> folder; // Name, time and source of every file in the data folder. The source as in archives/README.md.
Order order;
std::string error;
if (!FindOrder(folder, NamesIn(textOfPluginsTxt), order, error))
    return Log(error);
const std::unique_ptr<const Records> game = Records::Open(order.files, settingsThatStandInNoFile, error);

Room room;
if (const RoomPlace* found = game->FindRoom("ShetcombeFarm"))
    if (!game->ReadRoom(found->id, room, error))
        Log(error);
for (const Thing& thing : room.things)
{
    Base base; // Many things share one: keep those you have.
    if (!thing.off && game->ReadBase(thing.base, base, error) && !base.model.empty())
        Place("meshes\\" + base.model, thing);
    if (thing.exit)
        game->RoomOf(thing.exit->door); // The room behind the door.
}

Race race;
Read(*game, game->FindNamed("Nord"), race, error);
```

| To ask | |
|---|---|
| a form by its number | `Find`, `FilesOf`, and `ReadFields` for its fields as bytes |
| all of one kind | `OfKind`; for rooms and lands `Rooms` |
| a thing by its number | `ReadThing` |
| what is in a room or land | `ReadRoom` for the things; `FormsIn` for all, also ground, paths and what is deleted |
| the land at a place, and its ground | `RoomAt`; `FindLand` and then `Read` into a `Land` |

- **`Open` walks every file once** and keeps where everything is. All else is read from the source when you ask, by any number of threads. So the files must
  stay open and must not change.
- **The time of a file** decides the order, to a ten-millionth of a second. Rounded times put files that were copied together in another order.
- **Deleted does not mean gone.** Such a form is found, with the flag `FORM_DELETED`. `ReadRoom` leaves deleted things out.
- **`Form::atStart`** says what the running game has before anybody went anywhere. The others are the loose things and lands of masters.
- **Settings:** hand in the ones that the game has without a file, with their values. Then a name that is not among them is passed over, as in the game. Without a
  list every setting in the files is there.
- **`Thing::off`** is worked out, also for a thing that follows another one. `follows` and `against` are there for what changes in play.
- **The turn** is around z first, then y, then x, and each the other way round. `MatrixOf` makes a matrix of it, the same as `FromAnglesXYZ` of
  [core](../core). In no other order the three stones and the fallen candlestick of Shetcombe Farm lie flat on the floor `[measured]`.
- **Where one comes in** is not with the door in the room but with the one that leads to it: go to `exit->door`, find that thing in its room,
  and its own `exit` has the place and the turn.
- **`skippedFields` and `skippedRecords`** count what a room has that is not read yet.
- **A file cut off just between two groups** opens: compare `promised` with `records` and `groups` in `FileOn` if you want to warn.

## Checked

`game_files` and `compare.py` in [tools/files](../tools/files) do this with the files of a game you own. Here: the main file and the ten official plug-ins.

- 103,472 forms at the start, each with the same number, kind, flags and files as with a separate reader in Python that shares no code. For the main file alone 80,127. (The list has not been held against the running
  game's from here.)
- All 35,565 rooms and lands, the things in them and what those are: 1,101,244 lines, the same as with that reader.
- Every field of every form can be read, and every form of the kinds in `Kinds.h`.
- Not in these files, so only in the tests: partial and skipped records, two masters, and settings, effects or names that clash.
- `damaged records` made 0.86 million damaged files, some of them a plug-in over a good file: always an answer or a reason, and no place or height that is not finite. The tests and 20,000 damaged files with the
  address checker of MSVC: nothing.

Time on a Windows PC that did other work too, MSVC, with the files already in the memory of the system:

| | |
|---|---:|
| Open all eleven files, 283 MB | 230 to 340 ms |
| Most memory of the whole program meanwhile | 44 MB |
| A form by its number | 0.5 to 0.9 µs |
| The land at a place | 0.1 to 0.2 µs |
| The fields of a form | 10 to 17 µs |
| A room or land with its things, one by chance | 60 to 140 µs |
| The ground at a place, with all layers | 150 to 280 µs |

With six threads at once each answer from memory takes as long as with one, and each that reads from the disk 2 to 9 times as long: they wait for each
other at the one open file. A program that wants more can give a source with a handle for each thread.

## Weathers, climates and regions

`Weather.h` has them, for the part [weather](../weather): `Read` into a `Weather`, a `Climate` or a `Region`, as with the kinds above. Of a region it is its outlines and what it says about weather. `skippedFields` counts what else
stands there. All of the eleven files are read: 40 weathers, 19 climates and 212 regions, 14 of them laid over by a plug-in.
