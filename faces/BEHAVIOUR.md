# Faces: what the part must do

Draft 1 of the describing side, 24 December 2026, with what the builder left out or chose. It tells what goes in and what comes out, not how the present
program gets there. Together with the test cases in [tests/cases](tests/cases) it is what the part was built from. Questions go in [QUESTIONS.md](QUESTIONS.md).

Source tags: `[seen]` measured with the present functions as a closed box; `[files]` counted in the face files of the game with all its add-ons;
`[code]` found in the present program and written down as behaviour; `[own]` our choice, of the describing side or of the builder. Without a tag: `[seen]`, and it has test cases.

The game takes the headers of the part into its own sources, so those are C++14.

## In short

A person's face is **130 numbers**, in this order: 50 for the even shape (left and right the same), 30 for the uneven shape, 50 for the
colour. A fourth row, for uneven colour, has room in the files and is empty everywhere. The numbers are in the game's data, in saves and in co-op. The game
keeps them itself; the part gets them and gives them back.

The part does five things:

1. Read four kinds of file.
2. Move the points of a head, hood or helmet to a person's shape.
3. Make the picture that colours a head.
4. Move lips, eyes, brows and the length of hair.
5. Turn "older", "more like a woman" or one slider into changes of the numbers, and back.

## When, and how often `[code]`

| What | When |
|---|---|
| Control file | once, when the game starts |
| Movement file | when a head part or hair is loaded and is not in memory |
| Shape and colour file | the first time that a head part, hair, hood or helmet is given a face, if the file is not in memory. The game keeps them in a store of its own |
| Moving points to a shape | once per part of a head when a person appears; in the face menu for every part at every change of a slider |
| Colour picture | once per person when they appear; in the face menu at every change |
| Lips, eyes, brows | in play, every frame, for each head near enough to see it. **The only thing here that costs time while playing** |
| Length of hair | when hair is put on, and in the menu |
| Sliders | the face menu, and the look of a vampire |
| Age, man/woman | the face menu, the age of a vampire, and once per head to choose the picture with the wrinkles |

Loading happens on another thread than play. So reading must keep nothing that two threads share, and what has been read must be usable by two threads that only look. The game
guards the rest.

## The files

All numbers are little-endian. "Whole" is a whole number of 32 bits without a sign, "short" one of 16 bits with a sign, "float" 32 bits.
The game opens the file and gives you its bytes: from an archive or loose, that is not your concern.

Every file begins with 8 letters: five for the kind and three for the version. **Reading says no** when these letters are others, when the file ends
too early, and for a movement file when the counts do not add up (see there). Bytes after the end do not matter. `reading.json` has all of these.

After "no" nothing of the file may be used `[own]`. (The present program leaves half-read data behind; nothing needs that.)

A size in a file can be nonsense. Check it against the length of the file before you ask for memory `[own]`; the present program does not.

### Shape: `.egm`

| | |
|---|---|
| 8 letters | `FREGM002` |
| 4 whole | points, number of even directions, number of uneven directions, key |
| 40 bytes | spare, all zero |
| per direction, the even ones first | 1 float: the scale. Then for every point 3 shorts: x, y, z |

In the game always 50 even and 30 uneven `[files]`. The key only has to be given back.

### Colour: `.egt`

| | |
|---|---|
| 8 letters | `FREGT003` |
| 5 whole | rows, columns, number of even directions, number of uneven directions, key |
| 36 bytes | spare, all zero |
| per direction, the even ones first | 1 float: the scale. Then three pictures, red, green, blue. A picture is one byte with a sign for every place |

**The bottom row comes first in the file.** The cases, and the finished picture, have the top row first. Rows have no filling at the end.
In the game always 50 even and 0 uneven, and 256 × 256 or 32 × 32 `[files]`.

### Movements: `.tri`

| | |
|---|---|
| 8 letters | `FRTRI003` |
| 10 whole | points V, triangles T, four-sided faces Q, named points A, named places B, picture places X, flags, difference moves D, position moves P, extra points E |
| 16 bytes | spare, all zero |
| V + E times 3 floats | the points of the model at rest, then the extra points |
| T times 3 whole, Q times 4 whole | corners |
| A times | 1 whole (a point), a text |
| B times | 1 whole (a triangle), 3 floats, a text |
| only when the lowest bit of flags is on | X times 2 floats, then T times 3 whole and Q times 4 whole. When X is 0: V times 2 floats and nothing more |
| D times | a text, 1 float: the scale, V times 3 shorts |
| P times | a text, 1 whole: n, n whole: which points move |

A **text** is 1 whole, the length, and then that many letters, the last of which is a zero. The length counts the zero. When there is an earlier zero, the text ends there; when there is none, it is all letters `[own]`.

- A **difference move** says for every point how far it goes: short × scale.
- A **position move** takes the next n extra points, in order: the first move begins at the first extra point, the next where that one ended. They are the places where its points go.
- **The n of all position moves together must be E.** Else reading says no.
- A position move may name a point that the model does not have. That one is left out, and the others move `[own]`.

Only V, the points, the extra points and the moves are used. Corners and picture places need only be stepped over. Q, A and B are 0 and the lowest bit is on in every file of the
game `[files]`; still, a mod may have them, so step over them properly.

The game compares V with the number of points of the model, and does not use the file when they differ `[code]`. So give V back.

### Control: `.ctl`

The game has one.

| | |
|---|---|
| 8 letters | `FRCTL001` |
| 2 whole | key of the shape, key of the colour |
| 4 whole | how many numbers a face has: even shape a, uneven shape b, even colour c, uneven colour d. In the game 50, 30, 50, 0 |
| 4 lists of sliders, in that order | 1 whole: how many. Per slider: a, b, c or d floats, its direction; then 1 whole, the length of its name, and the letters. **No zero at the end here** |
| general, 5 times: for all peoples together, then for four separate ones | age for the shape (a floats and 1 float), age for the colour (c floats and 1 float), man/woman for the shape, man/woman for the colour |
| 20 times a + c + 1 floats | from one people to another. Not used |
| 5 times a + c + (a + c)² + a² + c² floats | the spread of faces. Not used |

Used are the names and directions of the even shape and the colour, how many sliders the uneven shape has, and age and man/woman for all
peoples together. The rest may be thrown away. **The file must still be as long as this says**, else reading says no.

## The sums

"Dot" of two rows: multiply them number by number and add everything.

### Sliders (`sliders.json`)

- The **value** of a slider is the dot of its direction and the person's numbers of that kind.
- To **set** a slider: work out (wanted − value now), and add direction × that to the person's numbers. No limits here; the menu has its own.
- In the game's file all directions have length 1 `[files]`, so the value afterwards is the wanted one. Do not count on that length.
- A slider that does not exist has the value 0, and setting it does nothing `[code]`.

### Age and man/woman (`general.json`)

Separately for shape and for colour.

- The **value** is the loose float of the file + the dot of its direction and the person's numbers. Age is in years. Man/woman is a number around 0; lower is more like a man.
- They are always **set together**, since their directions overlap:
  1. Hold the wanted age between 15 and 65, and man/woman between −4 and 4.
  2. dA and dM are what is wanted less what it is now, both worked out before anything changes.
  3. Find p and q so that adding p × (direction of age) + q × (direction of man/woman) changes the values by exactly dA and dM. With AA, AM and MM the dots of
     the two directions: p = (MM·dA − AM·dM) / N and q = (AA·dM − AM·dA) / N, where N = AA·MM − AM².
  4. Add that to the person's numbers.
- To set only one, the game gives the other its present value `[code]`. That one is held to its limits too, so an age of 70 becomes 65 when only man/woman is set.
- N is not zero in the game. When it is, or is less than a ten thousand millionth of AA·MM, change nothing: that small it is only what rounding left `[own]`. Nor when
  a wanted value is not a number `[own]`.

### A chance face `[code]`, no cases

Only for the button in the menu: every number of a given face + a chance number from the normal distribution (middle 0, spread 1) × strength × 1.5. The game's strength is 0.5. The game chooses
age and man/woman itself afterwards. It need not be the same faces as before `[own]`. Take the chance numbers from a source that the caller gives, not from the clock.

### Moving points to a shape (`shaped.json`)

Every point: place + the sum over all directions, even and uneven, of (the person's number × the scale of the direction × the shorts of that point).

- Says no, and moves nothing, when the person has **fewer** numbers than the file has directions, or the file has **fewer** points than the model. More is fine: the rest is not looked at.
- **A file that is not there is not a "no"**: it counts as a file without directions, so the points stay as they are. (The game gives this to every hat without a shape file.)
- The extra points of a movement file are moved along: the game puts them behind the points of the model, and the shape file has shorts for them too `[code]`.
- Two parts that touch, such as head and ear, have their own files. Equal points with equal numbers must give equal outcomes, or a seam opens. So do not let the outcome depend on the place in the row `[own]`.

### The colour picture (`coloured.json`)

For every place in the picture, and for red, green and blue apart. **All steps in whole numbers, and this must be exact.** "Cut" means: leave out what is behind the point, towards zero.

1. For each direction: cut(the person's number × 256) × cut(scale × 256) × the byte. Add these up in 32 bits.
2. Divide by 65,536. Here it becomes a number with a point.
3. Hold it between −255 and 255, and round down.
4. (that + 255) × 0.5, cut. This is the byte in the picture.

A number that does not fit in 32 bits in step 1 becomes the nearest one that does, and one that is no number becomes 0 `[own]`. The sum may go around.

The fourth byte, for see-through, is always 127. A place without any change is 127 for all four.

- `most` is how many directions join in: the first ones. 0 means 30, also when the file has more. More than the file has: all of them. The game asks for 0 in play, and for 5 or 10 for the body in the menu.
- Says no when the person has fewer numbers than the file has directions, also if `most` would not use them. In a face without uneven colour, a file with uneven directions is therefore a "no".
- A file that is not there, without even directions or without places: say no `[own]`. The present program breaks on it.
- The part gives back these bytes. Making the smaller sizes and packing them is the game's work, with our pictures part.

Never more than 30 directions are asked for, so the part keeps only the first 30 of a file, which saves 40% of the memory. The number that the file has is kept, for
the "no" above. Whoever does want more says so when reading. Asking a picture of more directions than were kept, while the file has them, is a "no" and not another picture `[own]`.

### One movement (`moved.json`)

With a strength s:

- **Only when s is above 0 and not above 1.** Else nothing happens. So 1.001 is not "a little more", but nothing.
- Difference move: every point + its difference × s. When the model and the move have not the same number of points, the smaller number.
- Position move: every point that it names + (its extra point − that point **at rest**) × s. "At rest" is the point after the person's shape, before any movement of this frame. The extra point has the person's shape as well.
- Moves are added on top of each other. The game chooses which, in what order and how strong `[code]`.

The game finds moves by name, with capitals and small letters the same `[code]`. It looks for: 16 sounds, 5 moods (Fear, Surprise, Anger, Happy, Sad), 8 for talking in a mood (`DispAnger1` to `4`, `DispHappy1` to `4`), 14 for
brows, eyes and eyelids, `VampireMorph` and, for hair, `HairMorph`. So give the names back as they are in the file. A name that it does not know, it leaves out.

## How exact

| What | Demand |
|---|---|
| What is read from a file | the same numbers. For a difference move, short × scale in 32 bits |
| The colour picture | the same bytes |
| Sliders, age, man/woman, moved points, movements | at most one in a million of the largest number in the input or the outcome, and never needs to be less than 0.000001 |

Why a tolerance is enough for the numbers of a person `[own]`: they only change in the menu, where a hand drags a slider, and for the look of a vampire. A saved face that is not touched does not go through these sums. The same
sums in 64 bits, rounded at the end, stay below that on all cases: at most 0.7 in a million.

## How fast

At least as fast as the present program. The times of both are in [README.md](README.md). One movement comes back every frame, so it must not ask for memory.

## What need not be built

Writing any of these files; the four separate peoples, going from one people to another and the spread of faces; the uneven sliders (only how many there are); a stored face with its own fine picture; named points and
places; anything about threads, archives or the store.

## The test cases

[tests/cases/files](tests/cases/files) has small files that the describing side made up itself. The `.json` beside it have one case per line. The answers come from the present
functions.

- Numbers with a point are written as their 32 bits, in 8 letters: `3f800000` is 1.
- `reading.json`: a file and what is in it. `ok` is whether reading said yes; **when `ok` is false, look only at `ok`**. A scale of `null` is one that the case does not tell.
- `cut-…-N` is the first N bytes of a good file, `longer-…` has bytes too many, `name-…`, `version-…` and `sixth-1-…` have another letter in front, `count-…` has a count that does not add up.
- `first` of a position move is the number of its first extra point, counted from the first point of the model.
- `gender` is man/woman. In `general.json` and `sliders.json`, `now` is before and `then` after; `face` is the numbers after.
- `rgba` is the finished picture, top row first.

There is also a file with the same about all face files of the game. It was made from those files, so it stays outside this repository. The tool `faces_compare` reads it.

**Not done yet:** the answers come from an ARM Mac, built so that every multiplication is rounded apart, as a PC does it. They have not been run on a PC processor. An ordinary ARM build differs by at most 0.0002 on moved points (of about 700) and 0.00002 elsewhere, within the tolerance; the files and the pictures are the same to the last bit.
