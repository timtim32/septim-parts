# Files of the core: what the part must do

Written by the builder in own words, after draft 1 of the describing side (24 December 2026), of which this is part 1. Where the two
differ, that draft counts.

Marks: `[seen]` measured with the present files as a closed box, `[code]` found in the present program by the describing side,
`[own]` our choice, `[doc]` from the public documentation of a system. Without a mark: `[seen]`.

## For both kinds

There are two kinds with one way of use: a file **on disk** and a file **in memory**. Who reads a model does not know which of the
two it has.

- The bytes, the number that each call gives back, what a line is, and when a file is good or bad: exactly as in the present
  program. Readers and saves rest on it.
- A read gives what there is: less than was asked, or 0, only at the end. The file stays good, and what was not filled in the
  caller's memory stays as it was.
- How much is read ahead or saved up never shows. The number that a caller passes is a hint; the game passes 10 to 256 KB. `[code]`
- One file belongs to one thread at a time. Two files may be used by two threads at the same time. `[code]`
- Nothing throws. `[own]`
- Numbers stand in a file with the lowest byte first, as in memory. `[code]` Turning them round is left out. `[own]`

**A line** is read letter by letter until a line end (byte 10) or until room - 1 letters are kept.

- The line end is taken but not given, and every byte 13 is left out, wherever it stands.
- The text always ends in a zero, for which the last place is kept.
- The answer is how many bytes were used up, with the line end and the 13s. So an empty line gives 1 or more, and only the end of
  the file gives 0. With room for one letter nothing is read.
- A line that is too long goes on in the next call.

**A text** is written without its ending zero.

## On disk

| Opened to | What happens |
|---|---|
| read | starts at the first byte; not there: bad |
| write | makes the file, or empties the one that is there, at once |
| append | makes the file, or goes on behind its last byte |

- A step goes to a number of bytes from the start, from here, or from the end. The number is added in all three: four before the end
  is -4.
- **Past the end** one may go. Reading gives 0 there, and writing fills the gap with zeros.
- **Before the first byte** makes the file bad.
- **Bad is for good:** reading and writing give 0, and a step does nothing. What was right before stays right, also on disk.
- A write that the disk refuses makes the file bad, and the bytes that waited are lost. `[code]` So does a read that the disk
  refuses. `[own]`
- The size is all bytes in the file, with those that wait to be written. A file that was never opened has size 0. `[own]`
- What is on disk before the file is closed is free. Afterwards everything is there.
- **Closing tells whether all bytes got there.** `[own]` That is: whether the system took them. Another call waits until the disk
  itself has them, for who must outlive a loss of power. `[own]`
- A file that turned bad is closed like any other. `[own]`
- **At a place:** up to n bytes from any place, without moving anything, from several threads at once. `[own]`
- Places have 64 bits. `[own]`
- A file is read or written, not both. The wrong one gives 0 and does no harm. `[own]`
- **Names** are UTF-8 on every system. `[own]` The part takes a name as it is: capitals, slashes, mods and archives are another
  part's work.
- **A folder is bad**, also to read. `[own]` An empty name too. `[own]`
- While a file is open, others may read, write, move or delete it, on Windows too. `[own]`

**Can this name be opened?** is a question by itself. It never makes, empties or changes a file, also when it asks about writing. `[own]`
For a file that is not there it says whether its folder lets one be made. `[own]`

**A way of its own.** The game may give two functions, one that opens a name and one that answers whether it can be opened; without
them files on disk are meant. `[code]` They are handed over as a value and not kept in one place for all. `[own]`

## In memory

- **Empty:** it grows by itself. Writing always goes to the end, and reading goes on from where reading was.
- **Over bytes of the caller:** only to read. A write gives 0 and changes nothing. The bytes are never freed, and must live longer
  than the file.
- It is always good, and it has no steps. Its size is all that was written, or the length of the caller's bytes.
- Its bytes can be handed over as one block, which the caller frees. `[code]` The file is empty again afterwards. `[own]`

## Differs from the present program

On purpose, all `[own]`:

| Present | Here |
|---|---|
| a step from here lands too far while bytes wait to be written | lands right |
| a file that turned bad stays open until the game ends `[code]` | is closed |
| closing does not tell whether the last bytes got there `[code]` | tells it |
| a folder, or an empty name, can be opened to read and gives 0 bytes | bad |
| asking whether a name can be opened to write empties the file or makes it | touches nothing |
