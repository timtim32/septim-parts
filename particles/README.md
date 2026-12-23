# Particles

Runs the game's effects that are made of many small pictures, such as fire, smoke and sparks. The game reads its model
file and hands over a description; the part keeps the particles and gives back what to draw. It has no dependencies and
needs no graphics card.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.
- `measured/`: the tool of the describing side that holds one measurement against another, with its limits.

**Built so far:** what the candle, the large torch, the large fire with smoke and the metal sparks need. That is a box or
a cylinder as the source, and the rules end of life, colour, growing and shrinking, turning, pull without turbulence, and
moving. The other sources and rules follow.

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
- **The length of a step** says what happened: 0 is a menu, longer than the life is a gap out of view, and below 0 is a
  clock that went back.
- **Threads:** `Step(system, input)` may run for different systems at the same time. The result is the same.
- **Memory** is asked for when a copy is made, 52 bytes for each particle that fits, and never while stepping. `Write`
  fills memory of the game's own, so a frame that is being drawn stays as it is.

## How it works

- Each particle draws from random numbers of its own, by the seed and its number. So the same ones are born at every frame
  rate, each at its own moment, also in the middle of a step.
- A step goes half the way, adds the pulls there, and goes the other half. That is exact for a pull that is the same
  everywhere. When a pull depends on the place, steps longer than 1/60 s are taken in pieces, at most 240.
- Places are 32-bit numbers from a point near the effect. At the edge of the world a slow flame would otherwise stand
  still.
- When a system is full, the moments at which places come free are worked out within the step, so that births do not wait
  for the next frame.
- Sine, cosine and powers of e are our own, so the same seed gives the same bits on every computer.

## How close it is

The four effects were run 50 times and held against the old particles at 60 steps a second, with
`compare_particles.py` and its limits. A difference fails when it is above 3% of the effect's own number, size and so on,
and also above what chance allows.

| Effect | At 60, 30 and 144 steps, 8 seeds each | Nearest to a limit |
|---|---|---|
| Candle | 24 of 24 pass | life, 0.78 of what is allowed |
| Large torch | 24 of 24 pass | place, 0.66 |
| Large fire with smoke | 24 of 24 pass | cover and place, 0.87 |
| Metal sparks | 24 of 24 pass | size, 0.96 |

The old particles, held against themselves with other seeds, come to 0.73, 0.61, 0.87 and 0.77.

**The sparks lie near a limit for a reason.** The old particles age twice in the step they are born in, so on average
theirs are 0.008 s older. Sparks shrink in the last 0.4 s, so ours are 2% larger just then. BEHAVIOUR.md asks for this
difference. With 40 more seeds one failed, by a hair: 3.0% at 1.17 s.

Speed, on an Apple processor and one thread: a step for 100,000 particles with a pull toward a node takes 3.4 ms in one
system and 1.5 ms in 1000 systems, and writing them 0.5 ms.

## Try files

    particle_measure EFFECT.json OUT.json --rate 60 --runs 50 --seconds 4 --seed 1
    python3 -I particles/measured/compare_particles.py OLD.json OUT.json --limits particles/measured/limits.json

The first runs an effect in the JSON of the describing side many times and writes what the particles did.
