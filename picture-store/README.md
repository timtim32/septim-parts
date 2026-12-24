# Picture store

The one book of all pictures on the graphics card: what is there, how many bytes it takes, what may be thrown away and
when, and what gives way when room runs short. It never talks to a card itself: it is told what the game wants, and
answers what must be done. No dependencies, no global state, no threads of its own; the header can be read by C++14.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

## Use

```cpp
#include "septim/picture-store/Store.h"

using namespace septim::picture_store;

Store store(roomInBytes, windowWidth, windowHeight);

// From any thread.
const Kind dxt5{VK_FORMAT_BC3_UNORM_BLOCK, 16, true};
const Given face = store.Want({512, 512, dxt5, 10, 1}, From::File);
if (face.fault == Fault::NoRoom)
    ... // It can be used all the same, and is 1 x 1 for now.

// In the thread that draws.
store.StartFrame(frame);
store.CardDone(lastFrameThatTheCardFinished);
const Id reads[] = {face.picture};
if (store.Pass(&target, 1, depth, reads, 1) != Fault::None)
    ... // A mistake, such as reading the target itself. Do not draw the pass.
if (store.Waiting())
{
    store.Take(things); // Before the draw itself.
    for (const Thing& thing : things)
        ... // Make, Fill, ThrowAway, Wait or ReadBack.
}
```

- **A picture keeps its number**, whatever happens to it on the card. Each `Make` has an `image` number of its own, so
  the program can hold its images in a plain table.
- **A `Make` of a picture from a file** is filled by the program, from that file, without the `skipped` largest sizes.
  The same picture can come by more than once: it went away for a while, or changes its size.
- **`ThrowAway` can be carried out at once.** The part has already waited for the card.
- **When a picture gets smaller**, the `ThrowAway` of its old image and the `Make` of the new one come out of one `Take`,
  in this order and with the same `picture`. So the program can keep the old image a moment longer and copy the smaller
  sizes from it, instead of reading the file. Its room is then taken a moment longer too: keep some free for that. One
  that gets larger or comes back is read from its file.
- **"From a file" is a promise**: the program can read it again at any moment. A picture for which that is not so is one
  of the game's own, and never gives way.
- **`ReadBack` of a picture from a file that is not on the card** gives the fault `NotOnCard`, and nothing to do: there
  is no image to copy, and its points are in the file.
- **`Wait` for the present frame** means: hand in what there is, and wait. It comes only when a target or a picture of
  the game would find no room otherwise, or when one frame has used up even the room for pictures of 1 x 1.

## Design

- **The bytes are those of the points alone.** A card rounds up and keeps some for itself, so give the part less room
  than the card has.
- **One thing can go over the limit:** pictures of 1 x 1, some 16 bytes each, that one frame draws with and drops by the
  thousand. They must stay until that frame is done. As long as the room stays the same, it goes over at most by the
  bytes of all pictures of 1 x 1 together, less the 1/1024 of the room that is kept back for them: with 1 GiB that holds
  65,536 of 16 bytes each, and with 5 MB some 300. When it is over, the store may still make a picture smaller; the
  total goes down with each.
- **What gives way is put in order once per frame**, and only when something does not fit. An order that fits looks at
  nothing but its own picture.
- **An order cannot fail halfway.** All memory that it may need is taken before anything changes.
- **A lock for each order**, held for a moment. While a picture is open for writing nothing is locked.

## Checked

`store_replay FOLDER` gives the store the recordings of the describing side, from the running game: a walk, loads, a
save, maps, another window and a card that ran full. They are not in this repository. On an Apple M5 Pro:

| Test of the describing side | What came out |
|---|---|
| 1. Replay, with room enough | In all six cases the numbers and bytes of `totals.json`, 262 to 355 MB at the end; nothing refused |
| 2. The card three frames late | Nothing thrown away before the card is done with it; at most 371 MB, with what waits for the card |
| 3. A load with 250 MB and with 200 MB | Never above the limit, no target refused, nothing of 1 x 1; 4 and 0 pictures smaller, 540 and 863 not on the card because nobody had drawn with them for long. No wait with a quick card; 3 and 4 in the whole load with one that is three frames late |
| 4. Another window | 67 targets made after it, none in the old size |
| 5. Passes | 1,076 good ones, none refused; each one that was changed to read its own target was noticed |
| 6 and 7. Borrowing; open and gone | In `picture_store_tests` |

| Time | Asked | Measured |
|---|---|---|
| A frame of the walk, with 15,000 draws that name their picture | 0.1 ms | 0.013 ms |
| An order in a load | 1 µs | 0.06 µs, and 0.15 µs with only 200 MB |

`picture_store_tests` runs without the game. A stand-in for the card carries out what the store says and notes every
step that a real card could not bear. It also gets 72,000 random orders with a card that is up to two frames late, and
orders from four threads at once.

- **Not checked:** on a real card, in the game beside the present way (test 8), and on a computer that is out of memory.
