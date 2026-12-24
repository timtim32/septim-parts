# Lists of the core: what the part must do

Written by the builder in own words, after draft 2 of the describing side (23 December 2026). Where the two differ, that draft
counts.

Marks: `[seen]` measured with the present lists as a closed box, `[code]` found in the present program by the describing side,
`[own]` our choice. Without a mark: `[seen]`.

## For all of them

- The outcome is exactly that of the present lists, step by step: which place is filled, which number comes back, and the order. It
  decides what others find and, for tables, the order in a save. `[code]`
- A counting pointer is let go at the moment when its item goes out, its place is emptied, or the list is cleared. `[code]`
- Two lists may be used by two threads at the same time. One list by two threads needs a lock of the caller. `[code]`
- Nothing throws, and no place is checked unless this page says so. Without memory the program ends. `[own]`
- A value may come from the list to which it is added. `[own]`
- The values of an array and of a set lie beside each other in memory.

## Array

Places with numbers, that may be empty. A place is empty when it holds zero or no pointer.

- **Size** is the highest place in use and 1, **filled** the number of places that are not empty, **room** how many places can be
  used without asking for more. When a place beyond the room is needed, the room becomes *that place + step*. A step of 0 counts as
  1. `[own]`
- Setting beyond the size moves the size along, also for an empty value.
- Taking out leaves a hole. When it was the last place, the size goes down by one, and never by more.
- Filling the first hole gives no place for an empty value.
- "Compact" closes the holes, keeps the order, and makes the room fit. Without holes it does nothing at all.
- Clearing keeps the room. A room below the size lets go of what does not fit. In both cases the first goes first. `[own]`
- Places that were never set are empty. `[own]`
- There is no largest number of places, so the large array is the same type. `[own]`

## Set

Values one after another; it may hold one twice. Taking one out moves the last one into its place, or, when asked, moves the rest
up. Replacing beyond the size does nothing. The plain array and the set with a choice of memory are this type too. `[own]`

## List

- A position points at one item and stays good until that item goes, whatever happens to the others. An item never moves in memory. `[code]`
- Finding from a position begins with the item there.
- Taking out at a position gives the next one, or none after the last.
- An item can be moved to before or after another; its position stays good.
- Taking out at the front or the end of an empty list gives an empty value. Inserting before no position is at the end, and after it
  at the front. `[own]`

## Table

From a key to a value. The order of a walk decides what stands first in a save, so it is exact. `[code]`

- A table is made with a number `n`, 37 when nothing is said, that never changes. The game uses 37, 101, 191, 701, 5,039 and 7,001. `[code]`
- A key counts as a whole number of 32 bits without a sign; a shorter one with a sign is made longer first, so -1 is 4,294,967,295.
- A walk goes by the remainder of that number divided by `n`, small to large. Among the same remainder the newest key comes first.
- A new value for a key that is there leaves it in its place. Taken out and set again, it is the newest.
- Asking for a key that is not there leaves the value of the caller as it was.
- During a walk the item that it has just given may be taken out, others may be added, and a second walk may go on. `[code]` Whether
  the walk sees what was added is free.
- The order of pointers as keys is free. `[code]`
- A table can have rules of its own: what a key counts as, when two keys are equal, and what happens when an item is added, gets a
  new value, or goes. `[code]`

## Table of text

A table with a text as key, and with an odd way with capitals that must stay.

- The number of a text: begin with 0, and for each byte multiply by 33 and add the byte, in 32 bits. A byte above 127 counts as
  negative. Found from the cases: of the well-known ways that were tried, only this one gives all their orders.
- For that number capitals and small letters differ. But two texts are equal when only the capitals of A to Z differ. Equality is
  asked only among the same remainder. So "Torch" and "torch" are one item when their remainders are the same, and two when not.
- Bytes above 127 must be exactly equal. An empty text is a key like any other.
- With a copy of its own, a table keeps the first text when a key gets a new value. With the text of the caller, it takes the new one.
- The key that a walk gives stays good until its item goes. `[code]`

## Pool

- Gives an object that is not out. The object is made once, never moves, and keeps what it held when it comes back. `[code]`
- Giving one back twice does no harm.
- Which object comes is free.
