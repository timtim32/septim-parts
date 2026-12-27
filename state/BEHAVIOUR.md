# How it behaves

In the builder's own words, from the page "The state of things" of the describing side (27 December 2026) and the order that goes with it. Marks: `[file]` seen in the game's files or in saves,
`[measured]` in the running game, `[code]` only read there by the describing side and not tried, `[decided]` by the user or in the order, `[own]` a choice of the builder. **A line without a mark is `[code]`.**

"The record" below is how something is at the start, as `Start` gives it `[own]`.

## A thing

- The state says only what differs from the record, belongs to the number, and is there also when the room is not in memory.
- **Gone is not off.** What is off can come on again. What is gone does not; only food comes back.
- **On and off.** A thing with a parent (`XESP`) is on when the parent is on; the other way round when the lowest bit of the second value is 1, and only that bit counts `[file]`. So down a whole row. A script cannot
  switch a thing that has a parent.
- **Pushed or moved by a script** are told apart: after days only the pushed one goes back. A thing that a script moved and somebody pushed later counts as moved `[own]`.
- **A door** is remembered as other than at the start. Open stays open for ever.
- **Two doors that lead to each other share lock and owner.** This side is asked first, then the other. Giving one side an owner takes it from the other.
- **A lock:** the field is there, so it is locked. Unlocked keeps level and key. Locking shuts an open door. The level is `field + 1.5 × his level`, cut, at most 99, when it goes with him; 1.5 is `fLeveledLockMult` `[measured]`.
  100 is "only with the key". **Fault that stays:** 100 that goes with him is 99.

| level | goes with him | his level | now |
|---:|---|---:|---:|
| 20 | no | 10 | 20 |
| 20 | yes | 1 | 21 |
| 20 | yes | 10 | 35 |
| 7 | yes | 25 | 44 |
| 80 | yes | 20 | 99 |
| 100 | no | any | key only |
| 100 | yes | any | 99 |

## What is in a chest or a bag

- For each kind the difference with the record, and piles of the pieces that are special. There are `record + difference`, never less than what is in piles `[own]`.
- **Fault that stays:** nothing in the record and a difference of 0 counts as 1. This part never keeps such a line.
- A pile has at most 32,767.
- **Lists by level** are drawn once, when somebody comes near for the first time, and kept, also when nothing of it is left.
- **When a new piece joins a pile:** a pile with an owner or a script takes nothing in. Else all that the pile has must be on the new one, exactly equal. **Fault that stays:** what only the new one has is lost.

One piece from the world `[measured]`:

| He has | He gets | Comes out |
|---|---|---|
| condition 80 | condition 80 | one pile of 2 |
| condition 80 | condition 79.5 | two piles |
| condition 80 | condition 80, stolen | one pile of 2, not stolen |
| condition 80 | condition 80, charge 30 | one pile of 2, no charge |
| a stolen one | an own one, or another stolen one | two piles |
| an ordinary one | a stolen one | 1 ordinary and a pile of 1 |
| a stolen one | an ordinary one | the same |

**A heap from the world in one go** `[measured]`. Two more faults that stay: the first heap of a kind is a pile, even with nothing special; and of a special heap that finds no pile only one piece stays special when he had a line for
the kind.

| He has | He takes | Comes out |
|---|---|---|
| nothing of the kind | 5 ordinary | a pile of 5 with nothing but a count |
| that pile of 5 | 3 stolen, or 3 ordinary | one pile of 8, not stolen |
| a pile of 2 like that | one of condition 80 | one pile of 3, all whole |
| 5 ordinary | 3 ordinary | 8 ordinary |
| 5 ordinary | 3 stolen | 8, of which 1 is stolen |
| one of condition 80 | 2 whole ones | the pile of 1, and 2 ordinary |

Out of a chest, or given by a script, a pile keeps its count.

- **Out** go the ordinary ones first, then pile after pile.
- **Whose:** his own things lose the mark of an owner when he takes them; those of another keep it, or get that of the chest or the room. Gold and arrows never get one.
- **A thing that is always there** (flag 0x400 in its own record) is a pile of one with its number, and has that number again when it is put down.
- **Put down** it has all of its pile but the quick key and the mark that a spell made it. In the room of somebody else it is his.

## Made while playing

- Numbers from `FF000800`, one row for things, persons and records. Those in use are skipped, also those whose file is not on. After `FFFFFFFF` it begins again. A number is given again only if it was the last one and the thing was thrown away wholly.
- A made thing that is gone is forgotten at once `[decided]`.

## Days

More than 72 whole hours away (`iHoursToRespawnCell`), counted as 24 × day + hour, cut. One rule for a room he comes back to and for all rooms before a save.

| State | After |
|---|---|
| gone | stays gone; food comes back |
| on or off, moved by a script, put down, door open, variables | stay |
| pushed | back |
| plant empty | full |
| lock of a door | stays |
| a chest that comes back (flag 2) | filled and drawn anew, and locked again if there is something in it |
| the same with a quest thing (flag 0x400 in the record of the kind) in it | only what came from lists is drawn anew |
| another chest | stays |
| a creature from a list, or called by a spell | gone |
| dropped by a person that is set back | gone: `ForgetDropped`, when the caller knows it |

A script can order that a room is set back: then at the next coming, whatever the hour, and made things go too, but not those of a quest.

## Saves and mods

- By name of the file and the last six digits `[decided]`; capitals do not count. Another order changes nothing.
- States of a file that is not on are kept, and come back with it; so do its things in bags, and its kinds as owner, key or poison `[decided]`. Meanwhile nobody sees them.
- A number that is another kind of thing now: its state does not count, and is kept `[own]`.
- Another main file: the save is refused. So is a damaged one, with a reason, and then nothing has changed.

| Before | He did | The mod says | Comes out |
|---|---|---|---|
| 10 arrows | took 4 | 20 | 16 |
| 10 arrows | took all | 20 | 10 |
| cup at A | pushed it to B | at C | at B |
| locked, 20 | nothing | 60 | 60 |
| locked, 20 | picked it | 60 | open, 20 |
| on | a script put it off | off | off |

Not here: saves of the old game, what a person remembers, magic at work, bodies that are cleared away, arrows that vanish, and scripts themselves.

## Not in it yet

- **Global numbers** (`GLOB`): a save of the game keeps them, and they go over those of the files. A number that a mod deletes with value 9 is 9 in a new game, and still 3 in one that was saved before `[measured]`. So the save of the
  clean game has to hold them too.
