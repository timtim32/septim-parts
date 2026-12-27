# Records

Reads the game's main data file (`.esm`): which rooms there are, what lies in one and where, what each thing looks like, lamps, and where doors
lead. It uses `common/files` and nothing else, keeps no global state and starts no threads.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [FORMAT.md](FORMAT.md): the layout, and where each fact comes from.
- [QUESTIONS.md](QUESTIONS.md): what is open.

**Started:** only what a room needs. Other records are counted by kind and stepped over by their length.

## Use

```cpp
#include "septim/records/Records.h"

std::string error;
const std::unique_ptr<const Records> game = Records::Open(source, error); // The source as in archives/README.md.
Room room;
if (const RoomPlace* found = game->FindRoom("ShetcombeFarm"))
    if (!game->ReadRoom(*found, room, error))
        Log(error);
for (const Thing& thing : room.things)
{
    Base base; // Many things share one: keep those you have.
    if (!thing.off && game->ReadBase(thing.base, base, error) && !base.model.empty())
        Place("meshes\\" + base.model, thing);
    if (thing.exit)
        game->RoomOf(thing.exit->door); // The room behind the door.
}
```

- **`Open` walks the whole file once** and keeps where everything is. Rooms and bases are read from the source when you ask, by any number of
  threads.
- **How many records the head of the file promises** does not count, as in the game `[measured]`. A record or group that runs past the end is refused.
  A file cut off just between two groups opens: compare `Promised` with `Groups` and `Kinds` if you want to warn.
- **A room inside without a light** is black, but for its lamps `[measured]`.
- **The turn** is around z first, then y, then x, and each the other way round. `MatrixOf` makes a matrix of it, the same as `FromAnglesXYZ` of
  [core](../core). In no other order the three stones and the fallen candlestick of Shetcombe Farm lie flat on the floor `[measured]`.
- **Where one comes in** is not with the door in the room but with the one that leads to it: go to `exit->door`, find that thing in its room,
  and its own `exit` has the place and the turn.
- **Outside,** things that are always there hang in one room of the whole world, and the rest in squares. `RoomOf` gives the one in which the
  file has the thing, so for most doors to outside that is the room of the world and not the square.
- **`skippedFields` and `skippedRecords`** count what a room has that is not read yet.
- **One file.** A mod that changes another file is not laid over it.

## Checked

`game_files` and `compare.py` in [tools/files](../tools/files) do this with the file of a game you own.

- The walk finds 1,167,016 records and 85,079 groups, together the 1,252,095 that the head of the file says.
- All 35,494 rooms, the 1,029,280 things in them and what those are, are the same as with a separate reader in Python, number for
  number.
- In the tests: files cut off and with bytes changed. `damaged records` made 2.8 million damaged ones, and 0.1 million with the address checker of
  MSVC: always an answer or a reason, and no place that is not finite.
- Time on a Windows PC that did other work too, MSVC, with the file already in the memory of the system: 120 ms to open the 277.5 MB, 22.5 MB of memory
  at most for the whole program, and 0.2 ms for a room of 55 things with its 36 bases.
