# Particles

Runs the game's effects that are made of many small pictures, such as fire, smoke and sparks. The game reads its model
file and hands over a description; the part keeps the particles and gives back what to draw. It has no dependencies and
needs no graphics card.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.
- `measured/`: the tool of the describing side that holds one measurement against another, with its limits.

**Built:** all sources and rules that the game's files use, and those of the format that no file uses but the page describes:

- sources: box, cylinder, ball, mesh, and lines between nodes;
- rules: end of life, colour, growing and shrinking, turning, pull with turbulence, drag, wind, push, bouncing off
  rectangles, the carrier's speed, particles that leave others, and moving.

## Use

```cpp
#include "septim/particles/Effect.h"

using namespace septim::particles;

// Once per model, on any thread. Copies share it.
std::string error;
std::shared_ptr<const Effect> effect = Effect::Make(description, error);

// Once per place in the world:
std::optional<Copy> copy = Copy::Make(effect, seed, error);
copy->Now(0).sizeScale = 2; // For this copy alone.

// Each frame:
copy->Step({seconds, whereTheModelIs});
if (copy->BoundsOf(0) && InView(*copy->BoundsOf(0)))
    copy->Write(0, memory, camera); // Living(0) entries of 36 bytes.
```

- **What changes over time** the game sets in `Now(system)` before a step: places, speed, size, life, angles, the strength
  of a pull, a rule on or off. A value that is no number goes back to that of the description.
- **Births** follow a `Timeline`. Every system starts with the one of its description; `Play` gives it that of a named
  sequence, from a moment in it, and `Stop` none.
- **A limit of births** a second, `Births::mostASecond`, is off by default. The present program makes at most 15 in a step;
  900 gives as many as it does at 60 steps a second, at every frame rate. The snow and the blood are fuller without it.
- **The length of a step** says what happened: 0 is a menu, longer than the life is a gap out of view, and below 0 is a
  clock that went back.
- **Threads:** `Step(system, input)` may run for different systems at the same time. The result is the same.
- **Memory** is asked for when a copy is made, 53 bytes for each particle that fits, and never while stepping. `Write`
  fills memory of the game's own, so a frame that is being drawn stays as it is.

## How it works

- Each particle draws from random numbers of its own, by the seed and its number. So the same ones are born at every frame
  rate, each at its own moment, also in the middle of a step.
- A step goes half the way, adds the pulls there, and goes the other half. That is exact for a pull that is the same
  everywhere. When a force depends on the place, steps longer
  than 1/60 s are taken in pieces, at most 240.
- The present program changes the speed first and then moves with it for a whole step. That puts particles half a step ahead,
  and one under a strong drag stops up to a quarter earlier. The part keeps this for the drag and for what is the same
  everywhere, at every frame rate.
- Places are 32-bit numbers from a point near the effect. At the edge of the world a slow flame would otherwise stand
  still.
- When a system is full, the moments at which places come free are worked out within the step, so that births do not wait
  for the next frame.
- Sine, cosine and powers of e are our own, so the same seed gives the same bits on every computer.

## How close it is

The third row was measured again after births were counted as in answer 2 of [QUESTIONS.md](QUESTIONS.md): the same 44 pass, and
two blood sprays come closer. The other rows are from before that.

Effects were run 50 times and held against the old particles at 60 steps a second, with `compare_particles.py` and its
limits. A difference fails when it is above 3% of the effect's own number, size and so on, and also above what chance
allows.

| Effects | Pass at 60, 30 and 144 steps |
|---|---|
| Candle, large torch, large fire with smoke, metal sparks, 4 seeds | all |
| 60 effects without sequences, no limit of births | 43 of 60 |
| The same with a limit of 900 a second | 44 of 60 |
| 16 effects with sequences and moving nodes, with that limit | 7 of 16 |

Why the others differ:

- **Age.** The old particles age twice in the step they are born in. So theirs are 0.008 s older on average and end up to a
  step earlier; where births are held back by the 15 in a step, it is twice that. BEHAVIOUR.md asks for the difference. A
  trial version that ages like the old one brought the statue, the dust clouds, a waterfall and the will-o-the-wisp's blood
  within the limits, and left only small differences in the other blood and the splash.
- **Births.** Without a limit the blood, the splash and the snow have more particles, up to four times.
- **Full systems that pulse.** Two fires and a barrier are always full. The same waves run through them, but a little
  sooner or later.
- **Rounds of two steps.** Four copies of one cloud ask for 4 births in each round; the old one gets about 3.4.
- **Stray particles** when a round starts over, as in the turret. BEHAVIOUR.md says not to copy them.
- **The larger effects** also differ in single numbers just after a burst begins. Not every one of those is explained.

Speed on one thread of an Apple M5 Pro, while other work was running: a step for 100,000 particles with a pull toward a node
takes 3.5 ms in one system and 2.3 ms in 1000 systems, and writing them 0.8 to 0.9 ms.

Most effects are small: a candle has 4 to 5 particles. There the time goes into what a system does around its particles, and
into fetching it from memory. So a step first looks whether the game changed a place, a rule or the wind since the last one;
if not, all of that still holds. 131 candles then take, in µs, with what it was before that in brackets:

| Their memory | Step | Writing |
|---|---|---|
| just used | 6 (10) | 4 |
| put away by other work since the last picture | 10 (15) | 4 |
| the same, and far apart in no order, as in a game | 14 to 18 (22 to 26) | 4 |

A rule `LeaveOthers` with 0 generations does nothing and costs nothing, unless the system also has walls or turbulence.

## Try files

    particle_measure EFFECT.json OUT.json --rate 60 --runs 50 --seconds 4 --seed 1
    python3 -I particles/measured/compare_particles.py OLD.json OUT.json --limits particles/measured/limits.json

The first runs an effect in the JSON of the describing side many times and writes what the particles did.

    particle_time 131 EFFECT.json ...

This says how long so many copies take in a picture, with their memory as in the table above, and gives a sum over everything they draw. After a change that should
only make it faster, the sums have to be the same.
