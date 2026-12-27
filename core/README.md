# Core

Points, matrices, turns, placements, colours, balls and planes: the mathematics under everything in the game, with what a
camera sees and what a ray hits, and how bones carry the corners of a body. The lists that hold everything: array, set, list, table and pool. Files. And a lock and a signal
for threads. Plain data, no dependencies, no global state. The headers can be read by C++14, and everything short is inline.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the mathematics must do.
- [SIGHT.md](SIGHT.md): the same for sight, camera, ray and box.
- [BONES.md](BONES.md): the same for bones and corners.
- [LISTS.md](LISTS.md): what the lists must do.
- [FILES.md](FILES.md): what the files must do.
- [THREADS.md](THREADS.md): what the lock and the signal must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

## Use

```cpp
#include "septim/core/Shapes.h" // Or one of the others: Numbers, Points, Matrix, Turn, Placement, Colour.

using namespace septim::core;

const Placement hand{FromAnglesXYZ(0, 0, angle), {10, 20, 30}, 1};
const Placement sword = hand * inHand;    // `inHand` hangs under `hand`.
const Point3 tip = sword * Point3{0, 0, 90};

Point3 way = tip - eye;
const float distance = Normalize(way);    // 0, and zeros, when there is no direction.
```

- **A positive angle turns the way of the game** in `Matrix.h`, and the way of the books in `Turn.h`. The names say which file
  you are in, not which way it goes: read the top of both.
- **A new point or matrix holds anything.** A new colour, plane or placement with missing parts does not.
- **`Between` does not choose the short way.** Change the sign of one turn first when `Dot` is below 0.

## The same bits

Many functions must give the same bits as the present program, on ARM and on x86_64. That depends on the order of a sum, and on
ARM also on what stands in one expression. So:

- Build it like the game: `-O2`, no fast mathematics, no flag about contraction.
- After a change to `Points.h`, `Matrix.h`, `Turn.h`, `Placement.h` or `Shapes.cpp`, run `core_compare FOLDER` on both processors. The
  test "bits" fails when something changed, but it cannot say which bits are right.

## Checked

- 11,705 measured cases on ARM and on x86_64 (run by Rosetta), with Apple's Clang: every function that must give the same bits
  does so in every case, and the others stay within their limits. Not counted are the cases that the description leaves
  out, and three with numbers so large that the present cross product goes beyond the largest float.
- The meaning of every function, on numbers of our own, in the tests.
- The speed, by the describing side: as fast as the present functions or much faster, but for the direction of a cross product
  and the matrix from an angle and an axis. The second takes 0.4 of its time since then, not held against the present functions
  again. The first was 2.0 times as slow on ARM and takes 0.8 of that now, with the same bits for 30 million pairs. It stays slower,
  about 1.5 times: it counts in doubles, and floats give other bits, and a wrong direction for two that are nearly parallel.
- Not checked: GCC on ARM, and the sine and cosine of Windows and Linux.

`core_compare FOLDER [FUNCTION]` shows for each function how far it is off, and for one function each case that is wrong.

## Sight, camera and rays

```cpp
#include "septim/core/Camera.h" // With Rays.h and Shapes.h.

View view = LimitNear({-0.7f, 0.7f, 0.4f, -0.4f, 5, 200000, false}); // Nearest becomes 20.
Matrix turn;
if (!LookAt(place, point, {0, 0, 1}, turn))
    ... // Too near, or straight up or down: `turn` is as it was.
const Placement camera{turn, place, 1};

// From the top of the scene down. `used` is a copy for each thing, so the next one beside it has the old one again.
void Draw(const Thing& thing, const ViewPlanes& planes, std::uint32_t used)
{
    if (!InSight(planes, thing.ball, used))
        return;
    for (const Thing& under : thing.under)
        Draw(under, planes, used);
}
const ViewPlanes planes = PlanesOf(view, turn, place);
Draw(scene, planes, planes.used);

// What is under the mouse.
const Ray ray = InSpaceOf(thing, RayThrough(view, camera, FromPixel(view, mouse, windowSize)));
TriangleHit hit;
if (Meets(ray, a, b, c, true, hit))
    const Point3 inWorld = thing * hit.point; // `hit.along` is the same number in the world.
```

- **`ToScreenOf`** gives the matrix for the graphics card, row after row, with a depth from 0 to 1.
- **`OnScreen`** gives the smallest rectangle that holds all of a ball, or the whole screen when part of it is behind the
  camera.
- **A ray through a side that two triangles share** always hits one of them. That counts on a compiler that does not join
  a product and a sum over two statements: with GCC on ARM add `-ffp-contract=on`.

**Checked**

- 2,454 measured cases on ARM and on x86_64 (run by Rosetta), with `core_compare FOLDER`: none wrong, and the corners of
  a box have the same bits. 91 of them lie on a border, where a tiny change of the input turns the answer around, and do
  not count. There the answers are the measured ones all the same, but for 11 of two views: those now say yes.
- The meaning of every function, on numbers of our own, in the tests. Also 300,000 rays at a side that two triangles
  share, and random views in which points are picked: what can be seen is never called out of sight.
- The time, with `sight_time`, on an Apple M5 Pro with other work running:

| | Each |
|---|---|
| A ball in sight, things all around | 1.4 to 1.6 ns |
| The same, things in the view, with all six planes on | 2.1 to 2.5 ns |
| A ray against a ball | 0.8 to 0.9 ns |
| A ray against a triangle | 4.2 to 4.7 ns |
| The rectangle of a ball on the screen | 4.3 to 4.7 ns |
| Two views that share space | 160 to 190 ns |

- Not checked: the present speed of the same questions, so whether "in sight" is as fast as now; the time on Windows and
  Linux; GCC on ARM; and anything in the game.

## Bones and corners

```cpp
#include "septim/common/Frame.h"
#include "septim/core/Bones.h"

// To draw: for each body once a picture, with one origin for all steps of it.
BodyBones body;
body.stands = stands; // How each bone stands in the world now.
body.bones = body.fixedCount = 40;
body.fixed = fixed;   // Out of the model.
BoneRows bones[MOST_PIECE_BONES];
if (const char* wrong = RowsOfBones(body, {Identity(), origin, 1}, list, count, bones, MOST_PIECE_BONES))
    ... // Leave the body out of this picture, and tell.
const std::uint32_t row = rows.PutBones(&bones[0].m[0][0], count);

// Where the corners of a triangle are now, for a particle. `skin` holds the lists of the model as they are.
const std::uint16_t corners[] = {12, 13, 40};
Point3 places[3], facings[3];
if (const char* wrong = CarryCorners(bones, count, skin, corners, 3, places, facings, 3))
    ...
```

- **Nothing means good.** A text means that something is wrong, and then nothing was written.
- **`RowsOfBones` may write to memory of the card itself:** it does so once, in rising order, and never reads it. `CarryCorners` reads the rows, so
  keep a copy for that.

**Checked**

- The 17 cases of the describing side, and 5,000 corners held against a plain copy of the sum in `common/shaders/bones.glsl`: within 0.001 unit.
- The time, with `bones_time`, on a Ryzen 9 5900HX laptop with Windows that other programs kept busy. The quickest and the middle round:

| | Each |
|---|---|
| A bone, to draw | 18 to 20 ns, middle 23 |
| A bone, into a space with a turn | 27 to 30 ns, middle 33 |
| A corner with its facing | 31 ns, middle 35 |
| A corner without | 20 to 21 ns, middle 25 |

- So 2,500 bones take 0.05 ms, and a hit on a body of 3,000 corners 0.09 ms.
- Clang compiles it for ARM and x86_64 without a warning, but was not run.
- Not checked: on a processor that has nothing else to do, with GCC, on ARM, and anything in the game.

## Lists

```cpp
#include "septim/core/Array.h"
#include "septim/core/List.h"
#include "septim/core/Pool.h"
#include "septim/core/Set.h"
#include "septim/core/TextTable.h"

Array<Light*> lights(8, 4);                       // Room for 8, and 4 more than needed when it is full.
const std::uint32_t place = lights.AddFirstEmpty(sun); // This number stays right: what is taken out leaves a hole.
for (std::uint32_t i = 0; i < lights.Size(); ++i)
    if (lights[i] != nullptr)
        Shine(*lights[i]);

List<Actor*> actors;
const List<Actor*>::Position rat = actors.AddEnd(aRat); // Good until this item goes.
for (auto p = actors.Front(); p != nullptr;)
    p = IsDead(p->value) ? actors.RemovePosition(p) : p->Next();

Table<std::uint32_t, Form*> forms(5039);          // The number decides the order of a walk, for good.
forms.Set(0x14, player);
for (auto& item : forms)                          // Always in the same order.
    if (IsOld(item.value))
        forms.Remove(item.Key());                 // The item that the walk has just given may go.

TextTable<Node*> nodes;                           // Keeps a copy of each text. BorrowedTextTable keeps yours.
nodes.Set("Bip01 Head", head);

Pool<Message> messages;
Message* const message = messages.Take();         // Holds what it held before.
messages.GiveBack(message);
```

- **Array:** places that may be empty. **Set:** values one after another, where the last one fills the gap. **List:** positions that
  stay good. **Table:** from a key to a value. **Pool:** objects that are used again.
- A table can have rules of its own: a type like `PlainRules` in [Table.h](include/septim/core/Table.h), with what differs.
- "Torch" and "torch" are equal in a table of text, but only when they come in the same row; otherwise they are two items. The game
  depends on it, see [LISTS.md](LISTS.md).
- `SetAt` does not check the room; `SetAtGrow` makes it.
- What goes out is let go at once, and after it is out: an object that looks at the list while it ends finds it right.
- An array and a set can be copied. A list and a table can only be moved, because positions and
  items point into them. A pool stays where it is.
- **Memory:** each list has its own, in pieces that grow. So two lists never wait for each other. A list that is cleared keeps at
  most 4 KB.

**Checked**

- All 5,657 steps in 126 cases of the describing side, with `lists_compare FOLDER`: the same answers and the same
  contents, and for the tables the same order. For the pool the rules were checked, because it may give another object.
- Counting pointers, objects that use the list again while they go, 200,000 items, values out of the list itself, many random
  actions against a plain model, and threads with lists of their own, in the tests. Also with the checks for memory, undefined
  behaviour and threads.
- The time, with `lists_time`, on an Apple M5 Pro with other work running, for pointers:

| | 10 items | 1,000 | 100,000 |
|---|---|---|---|
| Array: add, take out | 4.4 and 0.4 ns | 1.7 and 0.3 ns | 1.8 and 0.3 ns |
| Set: add, take out | 3.5 and 0.4 ns | 0.4 and 0.3 ns | 0.5 and 0.2 ns |
| List: add, take out | 2.0 and 1.3 ns | 1.6 and 2.1 ns | 1.6 and 1.7 ns |

  Memory for a new list is in the time for adding. Finding looks at one item after another: 0.1 ns for each in an array or a set, 0.3
  in a list. The present lists were timed by another program: 1.7 ns for adding to an array, and 4.3 ns for adding at the end of a
  list and taking out at the front, which takes 0.6 to 1.9 ns here, depending on the build.
- The tables, with whole numbers as keys. "Again" is taking one out and adding it:

| | add | find | walk | take out | again |
|---|---|---|---|---|---|
| 37 rows, 20 items | 2.2 ns | 0.5 | 0.6 | 0.9 | 2.8 |
| 37 rows, 1,000 items | 7.8 | 5.5 | 0.7 | 3.0 | 27 |
| 5,039 rows, 10,000 items | 1.7 | 0.7 | 0.6 | 1.2 | 4.4 |
| 5,039 rows, 100,000 items | 7.5 | 13 | 2.5 | 11 | 62 |

  The present table, with another program: finding 2.1, 17.4 and 3.6 ns for the first three, a walk 3.4 for the third, and "again" 10.1
  for the first. With texts of 14 to 18 letters, finding takes 13 ns among 20 items and 37 ns among 10,000. A pool takes 0.8 ns for taking
  and giving back.
- A table with few rows and very many items is slow, as now: it looks at all items of a row. Its number cannot change, because the
  order depends on it.
- Not checked: in the game, and with the memory of the game.

## Files

```cpp
#include "septim/core/Files.h"

DiskFile model("meshes/sword.nif");               // Good or bad: ask once, after opening.
if (!model.Good())
    return;
std::uint32_t count = 0;
model.Read(&count, 4);                            // Gives how many bytes came.
model.Go(-8, From::End);

DiskFile save(name, OpenTo::Write);
save.Write(bytes, size);
if (!save.Close())                                // Bytes were lost: the disk is full, for example.
    Warn();

const DiskFile archive("Meshes.bsa");
archive.ReadAt(place, bytes, size);               // From several threads at once; nothing moves.

MemoryFile made;                                  // Used like the others, by way of `File&`.
made.PutText("from here");
```

- **`Close` tells whether all bytes got there.** The end of the object closes the file as well, but tells nobody.
- **`Close` means that the system has the bytes.** `ToDisk` waits until the disk itself has them.
- **`ReadAt` gives fewer bytes than asked** at the end, and when the disk refuses. Hold the place against `Size` to know which.
- **`Opener`** opens a file by its name, on disk. A game may fill in two functions of its own that also look elsewhere, but
  there are none here for the game's archives: [archives](../archives) does not use it, and takes any row of bytes as a
  `files::Source`.
- On Windows several threads may use `ReadAt` on one file, but the system lets them in one after another.
- Reading ahead takes 64 KB for each file, unless the file is smaller or is read in one go.

**Checked**

- All 2,168 steps in 178 cases of the describing side, with `files_compare FOLDER`: the same answers and the same bytes on disk.
  In seven places [FILES.md](FILES.md) asks for something else than the present program does, and there that was checked.
- In the tests: random steps against a plain row of bytes with six sizes of buffer, names in other alphabets, places
  beyond 4 GB, a disk that refuses, a file that others move while it is open, and threads. Also with the checks for memory,
  undefined behaviour and threads.
- The time, with `files_time`, on an Apple M5 Pro with other work running and the file already in memory:

| | Here | The C library |
|---|---|---|
| Read 4 bytes, one after another | 3.1 ns | 14.4 ns |
| Write 4 bytes, one after another | 3.7 ns | 15.7 ns |
| A line of 43 bytes | 114 ns | |
| Open, read 32 MB in one go, close | 1.7 ms | 1.6 ms |
| 16 KB at a place | 1.1 µs | |
| The same with four threads at once, for each | 0.6 µs | |

- Not checked: in the game, the speed of the present files, and the time on Windows and Linux.

## Locks and signals

```cpp
#include "septim/core/Threads.h"

ThreadLock g_lock;                                // All zeros is free: may stand loose, and be used before `main`.
{
    const std::lock_guard<ThreadLock> held(g_lock); // Its holder may lock it again.
    g_list.push_back(work);
}
g_signal.Give();                                  // Always, also when the count may be up already.

// In the other thread. One signal can stand for several pieces of work, so take all there is.
g_signal.Wait();
```

- **`WaitAtMost`** says whether it took a signal or gave up. **`Give`** says whether the count went up.
- **`TimesHeld`** is about the thread that asks. It is 0 when another one holds the lock.
- **On the Mac** the lock is `os_unfair_lock`, so a thread that waits lends its priority to the holder. On Windows it is an
  `SRWLOCK`. Linux has none that is all zeros by promise, so there it is a number to sleep on.
- **A signal sleeps** with `futex` on Linux, `WaitOnAddress` on Windows (from 8 on) and `os_sync_wait_on_address` on the Mac. A Mac
  before 14.4 does not have that: there 64 fixed places to sleep, each a mutex and a condition, are shared by all signals.
- **On Windows** `WaitOnAddress` is in the library `synchronization`. CMake links it by itself; who links by hand adds
  `synchronization.lib`, or `-lsynchronization` with GCC. The part sets `_WIN32_WINNT` for its own file, so the program may have
  a lower one.
- Neither changes `errno`, and neither asks for memory.

### Why the order of memory is right

A processor, and most of all ARM, may let another thread see two writes in another order. Two words prevent that. A write with
**release** says: who reads this value also sees all that I wrote before it. A read with **acquire** is the other half: from here on
I see it. One without the other does nothing. **Relaxed** promises only that this one number itself is whole, and that a
thread never sees it go back in time.

**The lock**

1. `m_holder` is relaxed. Only a thread itself writes its own number there, and it writes 0 before it lets go. A thread always
   sees its own last write or a later one. So when it reads its own number it holds the lock, and when it reads anything
   else, old or new, it does not. Which other thread it saw does not matter.
2. `m_times` is a plain number. Only the holder touches it, so it is guarded by the lock like everything else.
3. What one holder wrote, the next one sees: the locks of the Mac and of Windows promise that. The lock of Linux does it
   itself: `Leave` writes FREE with release, and every way to get the lock reads that FREE with acquire. The other reads
   there only decide whether to look again, so they are relaxed.
4. Nobody sleeps for ever in the lock of Linux. A thread writes WANTED before it sleeps, and the system only lets it sleep while
   it says WANTED. `Leave` swaps the number in one go, so it finds that WANTED and wakes one. The woken one takes the lock as
   WANTED again, because others may still sleep, so the next `Leave` wakes the next.

**The signal**

Its state is one number of 64 bits: the count in the low half, and how many threads sleep in the high half. Every change is one swap
"if it is still what I saw", so nobody ever works with half of it.

1. **Work is seen.** `Give` writes the number with release, and whoever takes one off reads it with acquire. Changes by others in
   between, such as a thread that goes to sleep, do not break that: the rules of C++ let a release count on through every
   such swap after it.
2. **Also at the highest value.** `Give` then writes the number as it was. That looks useless, but it is not. If it only looked,
   a processor could show the count to `Give` while the work is still on its way. The other thread could then take that count, not see
   the work, and sleep, with nobody left to wake it. As both write the same number, one comes first. If `Give` was
   first, the other reads what it wrote and sees the work. If the other was first, `Give` finds room and the count goes up.
3. **A signal is not lost.** A thread makes itself known as a sleeper in one swap that only works while the count is 0. A `Give`
   after that sees the sleeper and wakes. A `Give` before that makes the swap fail, and the thread takes the signal. Between
   the swap and the sleep nothing gets lost either: the system looks at the count again in the same go in which it falls asleep.
4. **Who gives up takes nothing along.** It stops being a sleeper in one swap that also only works while the count is 0. When a
   signal came at the last moment, it takes that one. So the wake that was meant for it is never wasted.
5. **It may be thrown away.** That swap is the last time `Give` touches the object: it reads the highest value before it, and
   finds out in the swap itself whether somebody sleeps. After it only the address goes to the system, which looks for sleepers by
   address and does not read there. If something new stands there by then, a thread may wake once for nothing, and everyone
   who sleeps on an address looks again after waking.
6. Everything else is relaxed: it only decides what the next swap expects, and the swap fails when that was old.

**Checked**

- The four trials of [THREADS.md](THREADS.md) and four of our own. The tests do them in short, also with the checkers for data
  races, for memory and for undefined behaviour. `threads_trials` does them in full: fifteen times over on an Apple M5 Pro, with
  no fault. That is 150 million rounds with a lock and 15 million signals that were thrown away.
- The trials themselves: seven faults were put in on purpose, such as a signal that writes nothing at the highest value, or a
  lock that forgets a sleeper. The trials notice each of them, some only with a checker. **One kind stays unseen:** a `Give`
  that reads the signal once more right after its swap. That takes a nanosecond, and never went wrong here. So whoever changes
  `Give` must see to that by reading.
- The lock of Linux and the way to sleep of an older Mac were tried on a new Mac as well.
- The time, with `threads_time`, on an Apple M5 Pro with much other work running, the best of five:

| | Here | The standard library |
|---|---|---|
| A free lock, taken and given back | 5.5 ns | `std::mutex` 5.9 ns, `std::recursive_mutex` 8.4 ns |
| Once more by its holder, and given back | 2.0 ns | |
| Four threads that want it all the time, for each | 30 ns | 19 ns, 27 ns |
| Four threads that do something short in between, for each | 131 ns | 253 ns, 294 ns |
| Give a signal and take it, nobody sleeps | 5.3 ns | a mutex and a condition 10.9 ns |
| Two threads that wake each other, there and back | 4.5 µs | 5.9 µs |

- The lock of Linux, tried on the same Mac: 5.3 ns when it is free, and 41 and 130 ns with four threads.
- Not checked: in the game, the time on Windows and Linux, and a real Mac before 14.4.
