# Particles: what the part must do

For whoever builds the particle part. This page describes behaviour only. Together with the measurements beside it, it is
what you work from. Do not read Septim's or viblivion's source.

Source tags: `[code]` found in the game's own code by the describing side and written down as behaviour, `[file]` read
from the game's files, `[doc]` from the format description in niflib (BSD 3-clause, commit `8c81e207` of 2014),
`[measured]` measured on the present particles, one effect at a time, `[own]` our own choice. Nothing here rests only on the
source of the library that is replaced.

**The aim:** an effect keeps its mood, place, colour, moment and length. What the player sees looks as good as in 2006 or better, never
worse; it need not be the same picture. Numbers in this page are a guide to the feeling, not something to match exactly.

## In short

An effect is a model that holds one or more particle systems: a source where particles are born, and a list of rules
that move, colour, scale, turn and end them. The part gets that description as plain data, keeps the particles, and
gives back what to draw. The same rules serve a candle with 8 particles and an Oblivion gate with 23 systems.

## What belongs to this part, and what does not

The game shows particles in three ways. Only the first is this part's work. `[code]`

| | Made by | Where |
|---|---|---|
| Effects in models | the library this part replaces | fire, smoke, mist, magic, sparks, blood, splashes, gates |
| Rain and snow | the game itself: one fixed mesh and a shader | the weathers |
| Sparkles on a body or a blade | the game itself: a shader of its own, 38 of the 108 effect shaders | enchanted weapons, spells on a body |

Rain and snow do take their numbers from a particle model, once, when a weather begins. The part must therefore let the
game read the values of a description: births per second, life, size, speed, turning speed and the shape of the source.
`[code]`

## How much there is `[file]`

- 9612 models, 216 with particles, together 792 systems. 71 models have one system; the largest has 40.
- 23,632 effects are placed in the world. 14,626 of them are flames that the game hangs on candles, lamps and torches.
- 146 of the 216 models start and stop their particles by named sequences.
- 35 animation files of creatures also drive particles: ghosts, will-o-the-wisps, wraiths. They are counted, not studied.

| In one place, if everything runs at its highest rate | Half have up to | 90% up to | 99% up to | Most |
|---|---|---|---|---|
| Interior: systems | 11 | 45 | 117 | 243 |
| Interior: particles alive | 158 | 1047 | 4409 | 8354 |
| 5 by 5 cells outside: systems | 21 | 56 | 121 | 222 |
| 5 by 5 cells outside: particles alive | 587 | 2585 | 6489 | 18,943 |

Mods go further. `[own]` The part must handle 100,000 particles and 1000 systems.

## The input: one particle system

The game reads the model file and hands over plain data; the part does not read model files. `[own]`

**The source.** Every system has exactly one. `[file]`

| In the file | Systems | What it is `[doc]` |
|---|---|---|
| `NiPSysBoxEmitter` | 346 | A box: width, height, depth. In 201 systems all three are 0, so a point |
| `NiPSysMeshEmitter` | 168 | The surface of one mesh. Born anywhere on its faces (158), along its edges (9) or at the middle of faces (1); direction from the normals, always |
| `NiPSysCylinderEmitter` | 139 | A cylinder: radius, height |
| `NiPSysSphereEmitter` | 138 | A ball: radius |
| `BSPSysArrayEmitter` | 1 | Used by the fire ball: along the lines between the nodes below the source `[measured]` |

Each source also has speed, two angles for the direction, size, life, a colour, and a variation on all but the colour.
The colour is white in every file. `[file]` 60 systems, in files of an older version, have no size variation.

**The rules.** They stand in the file with a number, and in every file in the order of that number. `[file]`

| Number | In the file | Systems | What it does `[doc]` |
|---|---|---|---|
| 0 | `NiPSysAgeDeathModifier` | all | A particle ends when its life is over |
| 1000 | `NiPSysSpawnModifier` | all | Lets a dying particle leave others. Never used: always 0 generations |
| 3000 | `NiPSysColorModifier` | 660 | Colour and strength over life, 2 to 6 moments, straight lines between them |
| 3000 | `NiPSysGrowFadeModifier` | 581 | Grows to full size at birth, shrinks at the end, in seconds. Generations always 0 |
| 3000 | `NiPSysRotationModifier` | 404 | Turns the picture: first angle and turning speed, with variations, in either direction |
| 3000 | `BSParentVelocityModifier` | 11 | Gives a particle part of the speed of what carries it: the small torch, ghosts |
| 4000 | `NiPSysGravityModifier` | 462 | Pulls along the axis of a node (307 times) or toward a node (200 times). Up to 4 in one system |
| 4000 | `NiPSysDragModifier` | 53 | Slows down along one axis. Usually three at once, one per axis |
| 4000 | `BSWindModifier` | 6 | Follows the weather's wind; its strength is 0 in all six, so it does nothing `[measured]` |
| 4000 | `NiPSysBombModifier` | 1 | A push, as long as it is on. Off in the file; a sequence can switch it on |
| 5000 | `NiPSysColliderManager` | 49 | Particles bounce off flat rectangles, 1 (47 systems), 4 or 8. They never die or split on a hit |
| 6000 | `NiPSysPositionModifier` | all | Moves by speed |
| 6500 | `NiPSysMeshUpdateModifier` | 4 | Only in rain models, so not run |
| 7000 | `NiPSysBoundUpdateModifier` | all | Works out the box around the particles, every time |

**What changes over time.** Births per second and a birth switch for all systems. In some also: a rule on or off (162),
speed (55), strength of a pull (37), size at birth (36), life (17), direction (3). `[file]` Values come as a fixed
number, as curves with slopes, or as steps.

**Never in one system.** Drag with bouncing, wind or a push; bouncing with wind; the push with any pull or turning;
wind with a box or a mesh as the source. `[file]` Mods may do it, so it must work, but no test on the game's files can
show how it should look.

**Not in any file:** the field rules (air, vortex, turbulence, radial and others), trails, round colliders, particles
from particles. `[file]` Report them once in the log and leave them out. `[own]`

## Ranges `[file]`

| Value | Least | Half up to | 90% up to | Most |
|---|---|---|---|---|
| Particles that fit in a system | 1 | 100 | 485 | 20,000 |
| Life (s) | 0.17 | 1.3 | 3.3 | 67 |
| Speed (units a second; 70 units are about a metre) | 0 | 30 | 385 | 2550 |
| Size (units) | -1.1 | 12 | 150 | 1400 |
| Births a second, where fixed | 0.6 | 55 | 625 | 10,310,000 |
| Pull | -2758 | 180 | 450 | 22,500 |
| Share lost to drag | 0.01 | 0.25 | 0.4 | 1 |
| Bounce | 0 | 0.5 | 2.7 | 2.7 |

Odd values that must work:

- **Birth rates of 100,000 to 10 million** (9 models, nearly all spells). They mean: fill up at once, as far as particles
  fit. `[own]` At once, or within 0.2 s, are both good. The present program makes 15 per step, so at 60 steps a second it takes 0.2 s to fill room for 200.
  `[measured]`
- **Negative birth rates** (4 models) give no births at all. A negative size is kept as it is: the picture is then turned
  half around, which nobody sees. `[measured]`
- A third of all fixed rates asks for more particles than fit, so what happens when a system is full matters.
- A variation larger than the value itself: life in 44 systems, speed in 126.
- Growing and shrinking together longer than the life: 48 systems.
- A bounce above 1: particles leave faster than they came.

## What comes out

For each living particle: place, size, angle, colour with strength. For each system: a box around it, and how many are
alive. `[own]` The game draws each particle as a flat picture that faces the camera; one picture per system. The file
says how it is drawn: `[file]`

| Blending | Systems in files | Of the placed systems |
|---|---|---|
| Adds light (glow) | 533 | 89% |
| Covers what is behind it, by its strength | 252 | 11% |
| Others | 7 | |

- All but three say so themselves: they test depth and do not write it. 53 test the strength of a pixel.
- 73 systems move their picture, 2 play a series of pictures. The game does that, not the part.
- 95 systems hang under a node that turns to the camera.
- Four rain systems use small meshes instead of pictures. The part does not need meshes.

**World or model.** In 598 systems a particle, once born, stays where it is in the world while its source moves on; in
194 all particles move with the model. `[file]`, meaning from `[doc]`

## What the game asks for `[code]`

- **Time.** The game gives a time to each cell's effects every frame. It stands still in menus and when the world is
  held. The clock is set back after about four and a half hours, so the part takes a time step, never a clock time.
- **Out of view.** A placed effect outside the camera's view gets no updates, unless one of its sequences runs or its
  body moves. When it comes back into view, time has passed. See "Gaps and jumps".
- **Start and stop by name.** The game plays a named sequence of the model, and that sequence turns systems on and off.
  Stopping ends the births; living particles finish their life. `[measured]`
- **From the start, now.** Effects start in the middle of a frame. A fire ball with the game's fire damage asks for a full
  reset of all its systems when it hits. All particles are then gone at once. **Births go on where they are:** a repeating
  source with the rest of its round, a burst that is halfway with its other half, and one that has finished stays silent
  until a timeline starts it. `[measured]`
- **Catching up after loading.** A saved effect is run again from the start of its sequence, at most 300 seconds, in
  about 20 steps of at least 1/60 s. So a step may be 15 seconds long and must stay stable.
- **Changing one copy.** The game multiplies values of one copy, without touching other copies of the same model: for a cloud
  speed, size and life, for a hit speed, speed variation and size. It leaves the variations of size and life as they are, so a
  life that is halved keeps its whole variation.
- **Scale and turning.** Any node above a system may be scaled, 0.02 to 10 in the world's placed effects. 30% of the
  effects are scaled. Path, speed and picture all grow with it; life does not. `[measured]`
- **Gravity stays down.** For short effects that are placed at an angle, the game turns the nodes that pulls hang on
  back to upright. The part must use the node's direction of the moment.
- **Fading.** Objects fade in the distance; the game lowers the strength of the whole model and particles go along.
- **Copies.** One description is used many times at once. Copies share it and keep only their own particles.

### Where effects come from

| What | How the game drives it `[code]` |
|---|---|
| Candles, lamps, torches | A node named `FlameNode` plus one character gets a flame model as its child. Putting out takes the child away |
| A light that is off or under water | The flames stay, but their glow colour becomes black, so they add nothing |
| A spell in the hand | The model hangs on the hand; sequence `SpecialIdle_Cast`; removed when that has ended |
| A ball | `SpecialIdle_Projectile` in flight; on impact all stops and `SpecialIdle_AreaEffect` starts, its node scaled by the area: 1.75 per foot, from 2.5 to 100 |
| A cloud | The same model, with life times half the duration, speed times 0.75 and size times 2 per foot of area |
| A bolt | A shader of the game; only its impact is an effect |
| A spell on a body | `SpecialIdle_HitEffect`, placed at the body every frame; stays 2 seconds after it has ended |
| Soul trap, summoning | One effect at the place, `SpecialIdle_Soultrap` or `SpecialIdle_SummonEffect`. A mark in the second says when the creature appears |
| A hit | A dust, spark or blood model by material. For most, five copies of each are kept ready; when all five are busy, nothing shows. A blow makes a new copy of the blood each time |
| Something falls into water | One splash, scale 1, 0.75 or 0.4 by weight. Not in lava |
| A gate that closes | The sequence `Unequip` |
| Weather | Rain and snow as above; ash is an ordinary placed effect |

The game ends a short effect after its longest controller or its sequence, whichever is longer. The part must be able to
tell that length from the description.

## Numbers by chance

- The part has random numbers of its own, one sequence per copy, started from a number the game gives. It never uses
  the C library's, which the rest of the game shares. `[own]`
- The same start and the same steps give the same particles on every platform. That is for tests; players in co-op may
  see different sparks. `[own]`
- Unlike with trees, the old sequence need not be found. Nobody can compare one spark: averages and spread count. `[own]`
- Every variation is spread evenly between its ends. Where those ends lie differs per value, see the next chapter.

## Limits `[own]`

- Steps from 0 to 15 seconds. The look does not depend on the frame rate: at 30, 60 and 144 frames a second the averages
  are within 3% of each other. The present particles meet this for all but short bursts.
- **As good as the old:** measured with the same tool, the averages of a new part lie no further from the old ones than
  the old ones lie from each other with other random numbers, or the difference is below 3% of the effect's own number,
  size, speed or life. `compare_particles.py` says so per effect. Where "What we do otherwise" asks for something else,
  that counts.
- No global state. Different systems can be stepped on different threads, and the result does not depend on how many.
- The game draws one frame while it prepares the next, so what comes out for a frame stays untouched until it is drawn.
- No memory is asked for while stepping. A particle takes at most 64 bytes.
- Works without a graphics card. Working out the corners of the pictures is left to the shader that draws them.
- A description with broken values (not a number, no life, no room) gives an error or a system without particles, never
  a crash.
- C++17, no dependencies, MSVC, GCC and Clang.

## How the rules work `[measured]`

Measured with small effects in which one value changes at a time. Those effects, 185 cases with the whole effect in
plain words, are in `cases/cases.json`; what each did stands beside it. All of this happens in the units of the model, and the scale of the nodes above comes last: on a model
twice as large, pull, wind, push and drag all carry a particle twice as far. Where the present program does something
that looks like a mistake, the last chapter says what we do instead.

### Birth

- **Whole particles.** With 7.3 a second, particle 1 is born at 1/7.3 s, particle 2 at 2/7.3 s, and so on. A step gives
  birth to those whose moment has passed, and they get the part of the step that is left as their first movement.
- **The count starts anew each time the birth switch repeats.** The rest of a round is lost. A candle asks for 5 a second
  with a switch that repeats every 0.3 s: 1 per round, so 3.3 a second and 4.1 particles alive instead of 6.2. 16 of the 135 systems with
  such a switch and a fixed rate lose more than a tenth; the small torch and one of the smoking torches lose almost half of
  their sparks. **Keep this**, or those flames get fuller than they were.
- A switch that is off gives no births. The number in a round is births a second x the time that the switch is on, rounded
  **down**: 6.6 gives 6, and 8.9999991 gives 8 (2.6999998 a second for 3.3333333 s). But a number that lies only just below a whole one counts as that whole
  one. How close it has to be depends on its size: less than half of the last digit that a 32-bit number has there. That is 0.24
  in a million for a number between 4 and 8, 0.48 between 8 and 16, 0.95 between 16 and 32, and so on, twice as much for every
  doubling. The seconds that the switch is on count to the same precision, as the nearest 32-bit number. So 24.9999994 gives 25,
  9.99999978 gives 10 and 29.9999995 gives 30; but 14.99999948 gives 14, 99.9999959 gives 99, and 60 a second from 0.333333343 s to
  1 s gives 39. Counted birth by birth in about seventy systems. The files are full of both kinds. The four clouds of `se10aqueduct`, `se09breathactivate`, two blood sprays and `sigilstone01` show the difference.
- **A birth that falls on the very end of a round**, such as the 45th of 30 a second in a round of 1.5 s: the present program loses
  it in some rounds and not in others, depending on the clock. See "What we do otherwise".
- **Rounds of only a few steps** (4 births in every 1/30 s): how many come, 2 to 4 a round, depends on the frame rate and on the
  clock as well. At 240 steps a second all of them come. See "What we do otherwise".
- **At most 15 per step per system.** At 60 steps a second that is 900 a second, at 30 only 450. It shows in the blood sprays
  (1900 a second asked, 91 drops at 60 steps instead of 190) and in the water splash (3500 and 3000 asked: 91 and 61 drops
  instead of 350 and 200). `sky-snow` asks for 1202, but the game never runs that model: it builds its snow from the numbers, see
  the top of this page. `[measured]`
- **A stray particle when a round starts over.** In 126 systems of 46 models the file names two lengths for the round: that of the
  sequence, which counts, and another one. A particle born in the very step in which the round starts over then gets an age that
  is wrong by the difference, mostly below 0 (-3.0 s, -3.3 s). It starts far from its source and lives that much longer.
- A rate that changes over time: the rate of the moment counts. The rounding to whole particles is then done anew in every
  step, so at low rates the present number depends on the frame rate: a line from 0 to 40 a second asks for 20 per round
  and gives 15 to 22.
- **A full system** gives no births; the births of that moment are lost, and nothing is pushed out. Within a step births come
  before ends, so a place that becomes free counts from the next step on. In a system that is always full this costs up to a
  tenth of the particles.

### What a particle starts with

| Value | Lies between | |
|---|---|---|
| Life, speed | value minus and plus **half** the variation | a life below 0 is not born; a speed below 0 goes backwards |
| Size | value minus and plus the **whole** variation | |
| Both angles of the direction | the same | the first from the node's upward axis, the second around it, from x toward y |
| First angle and turning speed of the picture | the same | with "either way" on, half of them turn back |

| Source | Where it is born |
|---|---|
| Box | evenly in the box, its middle on the node |
| Cylinder | evenly over the height, middle on the node; the distance from the axis is even from 0 to the radius, so it is denser near the axis |
| Ball | the distance from the middle is even from 0 to the radius, and both angles are even from 0 to a full turn; so denser in the middle and toward the upper and lower pole |
| Mesh | every triangle of every mesh of the source has the same chance, whatever its size. A triangle that names a point twice (strips are full of them) passes its chance on to the next one in the list. On its face (how far toward the second corner is even from 0 to 1, the other two corners share the rest, so nearer to the second corner), in its middle, on one of its edges or in the middle of one, or on a point |
| Nodes (the fire ball's) | one of the nodes below the source by chance, and there a point on the straight line to the node above it. The direction is the upward axis of the system, not that of the emitter's node nor of the line |

A mesh gives the direction by its normals, the mean of the triangle's or edge's points. Two more ways exist in the format:
any direction by chance, and along a fixed axis.

### Which scale counts

A system has a scale of its own (`place`), and so has its source. They can differ: a street light has 0.75 and 1.

- **The scale of the system** counts for all that happens to a particle: speed, size, pulls, pushes, wind, and the distances
  in decay, range and falloff. Work it out in the space of the system and scale at the end.
- **The scale of the source** only stretches where in it particles are born, not their speed or size. The turn of the source
  turns the direction.
- The scale of a rule's node does nothing, but for a rectangle: that is as much larger.

### Over its life

- **End:** when the age passes the life.
- **Colour:** runs on the part of the life that has passed, 0 to 1, in straight lines. Before the first moment the first
  colour holds, after the last the last. Without this rule a particle keeps the source's colour.
- **Growing and shrinking:** in seconds. Growing is age / grow time, shrinking is time left / shrink time, and the smaller
  of the two counts; so when both do not fit in the life, a particle never reaches its full size. The least is 0.001.
  Growing and shrinking only touch the generation they name: 0 in every file.
- **Turning:** at the speed it was born with.
- **Rules switched on and off while particles live:** in the game only drag, the push and the carrier's speed. What the others
  would do then is free to choose.
- **Speed that changes at the source** (also life, size, angle) counts for particles born from then on.

### Forces

Units are units of the model, per second. "Strength" is the number in the file.

| Rule | What it does |
|---|---|
| Pull along an axis | speed grows by strength x 1.6 per second along the node's axis |
| Pull toward a node | the same, straight toward the node; a negative strength pushes away |
| Decay of a pull | times e to the power of -(decay x distance). The distance is to the node; for a pull along an axis only the part along that axis counts, on both sides |
| Turbulence of a pull | each step a kick by chance along each axis, evenly between minus and plus 500 x turbulence x its scale x the length of the step. Decay does not weaken it. Because the kicks are per step, the spread at 30 steps a second is 1.4 times that at 60, and at 144 it is two thirds |
| Drag | along its axis, speed loses part x 30 per second of itself: 0.1 leaves 5% after a second. A part of 1 stops it within two steps. Across the axis nothing |
| Range of a drag | whole within the range, then in a straight line to nothing at the falloff distance. Distance to the node in all directions |
| Wind | speed grows by 100 x strength x the weather's wind (0 to 1) per second, in the wind's direction. The weather's wind is the same for all effects. In the files the strength is 0, so **the wind does nothing**, also not to the ash of the Shivering Isles |
| Push | not one push but a steady one: speed grows by strength per second as long as it is on. Away from a point, straight away from a line (the axis through the node), or away from a plane on both sides (the axis stands on it). Weakening in a straight line (1 - distance / decay) or by e to the power of -(distance / decay); both only within the decay distance |
| Carrier | a particle always moves along with that part of the carrier's speed: when born it gets it, and when the carrier's speed changes, all living particles change too. The speed is that in the world times the scale of the system: a ghost whose system has scale 0.5 takes over half as much. Particles that move with the model would get it as well, on top of moving along, but no file of the game has that combination |
| Bounce | the part of the speed toward the rectangle turns around, then the **whole** speed is multiplied by the bounce, also the part along the rectangle. Works from both sides. Beside the rectangle it flies on |
| Particles that leave others | never used in the files. Where it is on: the others go on in the same direction, up to "direction chaos" x 180 degrees aside, at 1 to 1 + "speed chaos" times the speed |

### Gaps and jumps

| What happens | What shows |
|---|---|
| The clock stands still (menu) | nothing moves, and it goes on as if nothing had happened |
| No updates for longer than the life of the source, without its variation, births that repeat | the particles stand where they were and go on from there, as if no time had passed. So a flame is never empty when the player looks back |
| No updates for less than the life | the particles are that much older and further. Births are made up, but at most 15, and whole rounds of the birth switch are lost: after 1.3 s a source with a round of 1 s makes up 0.3 s |
| Births that do not repeat (a burst) | time goes on, however long: particles whose life has passed are gone |
| The clock goes back | all particles are gone, and births go on from the earlier moment. The game does not notice this itself and does not ask for a reset: a step below 0 is all there is to see. It hardly happens |
| 20 long steps after a load | steps longer than the life change nothing; shorter ones leave the effect thin for a moment |

### Frame rate

The ten test effects at 30, 60 and 144 steps a second, 50 runs each:

- Fires, torches, candle, smoke, mist, fire ball, sigil light: the mean number alive is within 3% at all three. The one
  exception is the small torch, whose single spark differs by chance alone.
- **Metal sparks:** at 30 steps two of the three systems have 29% to 37% less to see, because of the 15 per step. At
  144 the same as at 60.
- The gate: two of its bursts have 3% to 5% less at 30 steps.

**The measure for a new part is the old one at 60 steps a second**, at every frame rate. `[own]`

In the first second or so after a start the old one is a little uneven, because births come in whole particles.


### What we do otherwise `[own]`

| The present program | The new part |
|---|---|
| At most 15 births per step | As many as the description asks for, at every frame rate. The game's side hands over at most 900 a second, so that blood and splashes stay as they were; that is no rule of the part |
| A stray particle when a round starts over, see "Birth" | Born at its source, with age 0 |
| A new particle is aged twice for the step it is born in, so it ends up to one step early | Age and movement start at the same moment |
| Turbulence depends on the length of the step | The spread it has at 60 steps a second, at every frame rate |
| A pull toward a node with turbulence is not what it should be: without decay it pulls harder with the distance, with decay it pulls along the axis instead of toward the node | The rule of the table under "Forces". Nothing of the game changes: only six systems have both, and in two of them the strength is 0, in the other four the decay is 512, so that the pull is gone at a hundredth of a unit. `[measured]` A mod could show a difference |
| A changing birth rate is rounded in every step | The surface under the line, in whole particles |
| A birth on the very end of a round, or in a round of a few steps, is lost now and then | Always born. Flames with such rounds have 2% to 4% more than they had |
| Whole rounds of the birth switch are lost in a gap | After a gap shorter than the life, births as if the effect had run on |

## What the game gives and takes `[own]`

This is what the adapter in Septim will be written against. Names and shape are the builder's choice; what crosses is this:

**Once per effect model: a description.** Plain data, one entry per system, with the values of `effect.json` (README.md
says what each means). The part checks it and keeps it. Many copies of the effect share it. A description also answers:
how long does the effect last (its longest life after its last birth; endless when births repeat)?

**A timeline of births** says when particles are born: births a second (a number, or a line over time), the birth switch, the
round, once or repeating. An effect without sequences plays the one of its description from the start; a named sequence of a
model has one of its own for each system. The game hands a timeline over when it begins to play and says at which moment in
it to begin, or it says that nothing plays. The part keeps the clock from there. When nothing plays, no particles are born;
what lives goes on.

**Once per copy:** make it from a description with a seed; scale speed, size and life for this copy alone; reset it; throw it
away.

**Each step, per system,** the game gives everything else as it is at that moment, so that the part needs to know nothing of
curves and sequences:

- the length of the step in seconds. The game leaves steps out when the effect is out of view; the next step is then as long
  as that took. A step of 0 is a menu. So "Gaps and jumps" is decided by the length of the step alone;
- where the system, its source and the nodes of its rules are now: place, turn and scale in the world. During a step they
  move in a straight line;
- the values of the source and of the rules that have changed: speed, size, life, angles, the strength of a pull, a rule on or
  off. A test program works these out from `over time` in `effect.json`;
- the wind.

**Back, after each step, per system:** how many particles live, a box around them in the world, and for each: place in the
world, half the side of its picture, angle, colour with strength. In one piece of memory that stays as it is until the
next step.

**Tests of the part** measure effects themselves and write the same kind of file as the measurements here, so that
`compare_particles.py` can say whether they are good enough. A program that takes an `effect.json`, a number of steps a
second, a seed and a number of runs is the first thing to make.

## The first four

`fire\firecandleflame`, `fire\firetorchlarge`, `fire\fireopenlargesmoke` and `effects\metalsparks`. They have no sequences and
their nodes stand still, so `effect.json` says everything about them: a model made again from those words alone measures the
same as the game's own, within chance. In the three fires **up is y**: in the game the model turns to the camera around the
upward axis, and here it does not turn. The metal sparks fly out along y, and their pull is down, along -z.

Beside the particles, each fire also has a flat flame that turns to the camera and plays a row of pictures. The game draws
that; it is not in the numbers.

## The ten test effects

They hold 68% of what is placed in the world, and 97% of the placed effects use only kinds that occur in these ten.
165 of the 216 models are covered in that way.

| Model | Systems | Tests |
|---|---|---|
| `fire\firecandleflame` | 1 | the smallest and by far the most used: half of all placed effects |
| `fire\firetorchlarge` | 2 | flame and sparks, a pull upward |
| `fire\firetorchsmall` | 2 | speed taken over from the carrier, a mesh as source |
| `fire\fireopenlargesmoke` | 6 | smoke that covers, 35 s life, pictures of 850 units |
| `oblivion\environment\obcloud01` | 2 | mist: large, slow pictures |
| `oblivion\gate\oblivionarchgate01` | 23 | sequences, bouncing, many systems at once |
| `oblivion\sigil\sigillighttower` | 4 | room for 1450 particles, and eight of these stand in one hall |
| `magiceffects\fireball` | 3 | hand, flight and impact, drag, the source used once |
| `effects\metalsparks` | 3 | a short burst that moves with the model |
| `effects\seflamesofagnonmloopsm` | 4 | turbulence, curves with slopes |

Six more for what these miss: `magiceffects\destruction` (all at once), `effects\sefxashweather` (wind),
`creatures\wraith\skeleton` (a series of pictures), `magiceffects\conjuration` (the push),
`magiceffects\soultrap` (dark blending), `oblivion\clutter\traps\obturretbig01` (births at the middle of faces).

## Not part of the work

Reading model files, sequences, textures, drawing and its order, light, rain and snow, the sparkles of effect shaders,
sound, and what a hit or a spell does in the game.
