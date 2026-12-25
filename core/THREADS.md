# Locks and signals of the core: what the part must do

Part 2 of the draft of the describing side for files and threads (24 December 2026). `[code]` was found in the present program by
the describing side, `[own]` is a choice.

Small, and with no room for a mistake: a fault here is a game that stands still once in a hundred loads. Everything in this part
is `[code]` unless it says otherwise.

## The lock

| Action | What it does |
|---|---|
| `lock` | waits until no other thread holds it. **The thread that holds it may lock again**, and then has to unlock as many times |
| `unlock` | the last one lets the others in. Only the thread that holds it calls it |
| `times held` | how many times its holder has locked it; 0 when it is free. Only the holder asks, to see whether it is the outermost |

- Taking it twice must stay: functions that lock call each other, in 113 source files.
- **It has to work before the program has started properly.** Some 20 locks stand loose in the program and are made before `main`,
  in no fixed order, and other things made at that moment may use them. So a lock may not need anything that is made later. A lock
  that is all zeros in memory should be a free lock. `[own]`
- Locks are held for a very short time, mostly nobody waits, and they are taken many thousands of times a frame. A free lock must
  therefore cost no call to the system. `[own]`
- Which thread comes first when several wait is free. Nothing counts on it.
- Now each lock is 128 bytes and stands on a multiple of 128, so that two locks never share a piece of the processor's cache. Not
  needed for the outcome; the adapter keeps the place in the old objects. `[own]`
- There is a second kind without `times held`. One kind is enough. `[own]`

## The signal

A number with a highest value, 1 almost everywhere: a thread sleeps until another one says that there is work.

| Action | What it does |
|---|---|
| `make count most` | |
| `wait` | when the count is above 0: one off, and go on. Otherwise sleep until it is |
| `wait at most t` | the same, but gives up after t milliseconds. The answer says which of the two it was |
| `try` | one off and yes, or no at once |
| `signal` | one on, and one sleeper wakes. **At the highest value nothing happens**, and that is no error |
| `count` | how many are left |

- **A signal that is given before the other thread sleeps is not lost.** That is the whole reason for the count. With a highest
  value of 1, two signals before one wait are one: the woken thread looks for all the work there is.
- **Always give the signal**, never look at `count` first to see whether it is needed. That was done once, and a load then waited
  for ever, once in a great many times.
- `signal` and `wait` hand over memory: what the one thread wrote before the signal, the other one sees after the wait. On ARM
  that does not come by itself.
- One signal object may be thrown away right after a wait on it came back. `signal` in the other thread must not touch it any more
  by then. `[own]`

Faults of today, not to be copied: `count` is kept in a second number beside the real one, `try` does not take one off there, and
after a wait that ended by giving up nobody can tell that it did.

## Counting together

Adding and taking off one, in one go for all threads, with the new value as answer. Used to count who still holds an object: at 0
it goes. The standard library has this; no part of our own is needed. `[own]`

## The threads themselves

Starting threads is game code, and Septim's own code uses those of the standard library. Nothing to build.

## How to try it

No table of cases: what matters cannot be seen step by step. The describing side asks for these four tests, with the checker for
data races on, on ARM and x86_64:

1. eight threads that lock, sometimes three deep, and count in a plain number: the number is right after ten million rounds;
2. one thread puts work in a list and signals, one takes it out, highest value 1, a million times without a pause: it always ends;
3. the same with a signal object made and thrown away for every piece of work;
4. a hundred threads that wait at most 1 millisecond while signals come: signals taken + signals left = signals given that did not
   meet the highest value.
