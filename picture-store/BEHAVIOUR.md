# Picture store: what the part must do

Written by the builder in own words, after the first version of the describing side (24 December 2026). Where the two
differ, that version counts.

Marks: `[code]` found in the present program by the describing side, `[counted]` counted in the running game, `[card]`
how graphics cards work, `[own]` our choice.

## In short

The game keeps some 1,300 pictures on the graphics card, 260 to 340 MB. Most come from files and never change; about 35
are drawn into, and those take half of all bytes. `[counted]` Now nobody knows the total, and the game crashes when the
card is full. This part is the one book in which every picture stands. It is told what the game wants and answers what
must be done on the card, and when. It talks to no card, reads no files, starts no threads and has no global state.
`[own]`

Not its work: making anything on the card, reading picture files (`pictures`), and what is drawn into what.

## What the game asks

- **From files:** handed over whole, from several threads, in bursts: 362 pictures and 60 MB in one frame of a load.
  Every size is possible. They do not change afterwards. `[counted]` Each can be read again at any moment and from every
  thread; what cannot, the caller gives as made by the game. `[code]`
- **Made by the game:** faces, tables, maps, films, and tree shade on the ground. Such a picture may stay open for
  writing for many frames, is drawn with meanwhile, and may be thrown away while it is open. `[counted]`
- **A change while the card may still draw with a picture:** what was drawn before shows the old points, what is drawn
  after it the new. `[code]`
- **Targets** (what is drawn into) are borrowed by width, height and kind, given back, and lent again. Their content is
  then worth nothing. One that nobody borrowed for a whole frame goes, unless the game said that it stays; in a menu
  nothing goes. `[code]`
- **No pass reads what it draws into.** Refuse it. A depth picture is never smaller than the picture beside it.
  `[counted]` `[code]`
- **Reading back** stops everything until the card is done, so never one per frame. `[code]` `[own]`
- **Another window:** all targets go, pictures from files stay. Only what somebody asks for is made again, never in the
  old size. `[own]`

## What the part does `[own]`

1. Every order gives the picture a number, and that stays the same whatever happens on the card.
2. "Throw away" comes out only when the card is done with the last frame that had to do with the picture, filling
   included.
3. Bytes: all sizes and sides together; DXT in blocks of 4 x 4 points, at least one.
4. When something does not fit, in this order, until it does:
   1. targets that nobody borrowed;
   2. pictures from files that were not drawn with for 600 frames, the one that was unseen longest first, and no more
      than needed; they are made again when they are asked for;
   3. waiting for the card, when pictures that nobody needs any more still hold bytes; at most once per frame. A wait
      stops the game and can be seen, reading one file again seldom can;
   4. a new picture from a file without its largest size, then without two;
   5. the largest pictures from files, each one size smaller. The longest side is never made smaller than 32 points, and
      a picture with one size can only go whole.
5. A target or a picture of the game is never refused while a picture from a file can still give way, also when that
   came in the same frame and the card must be stopped halfway for it. If it cannot be, the answer is a fault and a
   picture of 1 x 1 that can be used in every order. Never nothing.
6. When there is room again, pictures get their largest sizes back, a few per frame.
7. Throwing away the old image of a picture and making the smaller one come out together, so that the caller can copy
   the one from the other.
8. Reading back a picture from a file that is not on the card is a fault.
9. The part never waits itself. The same orders give the same answers.

## Good is

The seven tests of the describing side on its recordings, under 0.1 millisecond per frame in the flight, and under 1
microsecond per order in a load.
