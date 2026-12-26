# Animation: what the part must do (draft 3, 2026-12-23)

For whoever builds the animation part. This page describes behaviour only. Together with the game's own files and the
measurements in this folder it is what you work from. Do not read Septim's or viblivion's source.

Tags: `[seen]` tried on the present program from outside and compared, `[code]` found in the present program by the
describing side and written down as behaviour, not tried separately, `[file]` counted in the game's files.

Chapters 1 to 4: the value of a track at a moment. Chapters 5 to 10: the clock, blending, the root, text keys, and what the
game asks.

## 1. In short

An animation is a set of **tracks**. A track says how one thing changes over time: the place, turn and size of a bone, a
number (how far a face is morphed, how see-through a flame is), a colour, or yes or no. The part answers one question very
often: what is the value of this track at this moment? Everything else is choosing the moments and mixing the answers.

What must be exact, and what is free:

- **Exact:** the length and tempo of an animation, the moment of every text key, where the root goes, and the pose at the
  moment of a hit. Exact means within the limits of chapter 4, not to the last digit.
- **Free, as long as it looks as good or better:** poses while two animations blend, smoothing, and how precisely a
  character far away is moved.

What the files hold `[file]`, over 2,327 animation files (`.kf`) and 9,594 models (`.nif`) of the game and its additions:

| Tracks in sequences: 170,951 | Share |
|---|---|
| do not change at all: one value for the whole animation | 31% |
| packed splines (chapter 3) | 34% |
| lists of keys (chapter 2) | 35% |

- 160,000 of them move a bone or a part of a model. The rest: 4,100 morph a face or shape, 1,900 show or hide something,
  4,100 steer particles, and 700 change a colour, a texture's place, see-throughness or the picture of a flame.
- Five kinds cover 98% of all channels that change: straight turns, packed splines, three angles with
  slopes, straight places, and numbers with slopes.
- Only two ways to go on at the end occur: start again (`loop`) and stay at the end (`clamp`). "There and back" does not
  occur in any file, playing backwards does not either, and every speed is 1.
- In every `.kf` file each track starts at 0 and has its last key exactly at the end of the animation.

## 2. Tracks made of keys

A key has a moment and a value. Between two keys at moments t0 and t1, let `u = (t - t0) / (t1 - t0)`, from 0 to 1.

**On a key.** At the moment of a key the answer is that key's value. Two keys at one moment make a jump: at the moment
itself the first of the two counts, right after it the second. `[seen]`

**One key** gives that value always. `[seen]`

**Before the first key** the present program carries the first piece on backwards (a straight line stays straight, a curve
goes on as a curve, a turn keeps turning). **After the last key** its answer has no meaning. Neither happens with the
game's files, because the moment asked for is always kept between the begin and end of the animation. For a mod's file
where a track is shorter than its animation: hold the first or last value. `[seen]` for the first, `[code]` for the rest

**A channel without keys** (place, turn or size) has the fixed value that stands with the track. Is there none either
(the file then holds -3.4028235e38), then the track says nothing about it, and the bone keeps what it had. That is not
the same as 0. `[seen]`

### 2.1 Numbers, and places and colours component by component

p and q are the values of the two keys. `[seen]` for all of these

| Kind in the file | Value |
|---|---|
| 1, straight | `p (1-u) + q u` |
| 5, step | p until the next key's moment, from that moment on q |
| 2, with slopes | the cubic `p + (a + (3(q-p) - 2a - b + (a + b - 2(q-p)) u) u) u` |
| 3, tension, continuity, bias | the same cubic, with a and b worked out below |

For kind 2 the file gives each key two slopes: the first arrives at the key, the second leaves it. a is the second slope
of the earlier key, b the first slope of the later key. **They count per piece, not per second**: a piece of 4 seconds
with the same slopes has the same shape as one of 1 second, only slower.

For kind 3 a key has a tension T, continuity C and bias B. With d1 = this value minus the one before, d2 = the next minus
this, w1 and w2 the lengths of the piece before and after:

    arriving:  b = (1-T)/2 · [ (1-C)(1+B) d1 + (1+C)(1-B) d2 ] · 2 w1 / (w1 + w2)
    leaving:   a = (1-T)/2 · [ (1+C)(1+B) d1 + (1-C)(1-B) d2 ] · 2 w2 / (w1 + w2)

At the first key take d1 = d2 and at the last d2 = d1, both with w1 = w2. This is the well-known method of Kochanek and
Bartels (SIGGRAPH 1984).

### 2.2 Turns as four numbers

A turn is stored as w, x, y, z. It turns a column vector, right-handed; the matrix has `1-2(yy+zz)` in its first corner
and `2(xy-wz)` right of it. Two turns that differ only in sign are the same turn.

**Signs first.** Go through the keys once from the first on, and flip the sign of a key when its product with the one
before it is negative. So the way between two keys is always the short one. `[seen]`

**Kind 1, straight:** from p to q over the shortest great circle at even speed. `[seen]` The present program does not go at
fully even speed. The difference is at most 0.04 degrees while two keys lie less than 90 degrees apart, 0.14 at 120
and 0.84 at 150, and nobody sees it. In a sample of 58 files 99% of the steps are smaller than 24 degrees and 1 in 15,000 is
over 120.

**Kind 5, step:** as for numbers. `[code]` for files, `[seen]` for made-up tracks; no file of the game has it for turns.

**Kind 2 and 3** go over a bent path, in the way of Shoemake (1987): `[seen]`

    way(way(p, q, u), way(h, k, u), 2u(1-u))

where `way` is the straight kind above, h is the helper of the earlier key for leaving, and k the helper of the later key
for arriving. With `log` and `exp` of a turn, q⁻¹ its inverse, `before = log(prev⁻¹ q)` and `after = log(q⁻¹ next)`:

- kind 2, one helper per key: `q · exp((before - after) / 4)`. At the first and last key the missing neighbour is the
  key itself. No file of the game uses this kind for turns.
- kind 3, with w1 and w2 as above and s = 1/(w1+w2):

      leaving:   q · exp( ½ [ w1 s (1-T) ( (1+C)(1+B) before + (1-C)(1-B) after ) - after ] )
      arriving:  q · exp( ½ [ before - w2 s (1-T) ( (1-C)(1+B) before + (1+C)(1-B) after ) ] )

  At the first key `before` is nothing and w1 = 0; at the last `after` is nothing and w2 = 0. Note that the leaving
  helper has w1 and the arriving one w2, the other way round than for numbers. 960 tracks in the game have this kind.
  With even speed the difference with the present program is usually below 0.01 degrees, but it reached 7.5 in one attack,
  where keys lie far apart. A simpler smooth path through the same keys is allowed if it stays within about 1 degree;
  57 of these tracks are in animations with a `Hit`, so that holds at that moment too.

### 2.3 Turns as three angles (kind 4)

Three separate number tracks, for the angles about x, y and z in radians, each with a kind and keys of its own. An axis
without keys has angle 0. Work out the three numbers, then turn about x first, then y, then z:
`turn = Z(z) · Y(y) · X(x)`. `[seen]` The angles are not shortened: 6.28 is a full round.

### 2.4 Yes or no

Steps, as kind 5. Two sorts of track have the same keys: `[seen]`

- The common one says what holds at the moment asked for. What came and went between two questions is missed.
- `NiBoolTimelineInterpolator` misses nothing: if the answer is the same as last time but the other answer occurred since,
  it gives the other answer once, and the true one at the next question. It also looks round the end of a loop. Used by
  29 models, to start and stop particles.

### 2.5 Along a curve

`NiPathInterpolator`, 91 tracks in 16 models (butterflies, sparks, spells). Two lists of keys: a curve of places, whose
own moments do not matter, and a number that says which share of the curve's **length** has been covered, 0 to 1. Beyond
1 it starts again. The thing also turns with the curve: `[seen]`

- its x axis points along the curve, y is level (`up × ahead`, brought to length 1), z is `ahead × y`;
- the file's follow axis changes that: with 1, y points along the curve and x to minus level; with 2, z points along it
  and x to minus the third direction.

Bank and smoothing stand in the files and do nothing there. `[code]`

### 2.6 What does not occur

No file of the game has: a target to look at, a track with only a turn, colours or points as splines, keys of
kind 0. An unknown kind is a bad file: refuse it.

## 3. Splines

57,661 tracks of bones and 571 of numbers. A cubic B-spline over the time from its begin to its end, with
`x = (t - begin) / (end - begin)` times the number of pieces. `[seen]`

- n points give n - 3 pieces of equal length. The first and last knot count four times, so the curve starts in the first
  point and ends in the last; in between it passes near the points, not through them. n is 4 or more.
- Knots: 0, 0, 0, 0, 1, 2, ..., n-3, n-3, n-3, n-3. The value at a moment depends on four points. At the very end use the
  last piece.
- All splines of one animation usually have the same n, so the four weights need to be worked out once per moment.
- A turn's four numbers are run separately through the same curve and then brought to length 1. The signs of the points
  are used as they stand, without the flipping of chapter 2.2.

**Packed.** All but 30 tracks (one file) store the points as whole numbers of 16 bits, with an offset and a half range per
channel: `point = number / 32767 · half range + offset`. `[seen]` One pair serves all components of a channel.

A channel without points has the fixed value that stands with the track, or nothing, as in chapter 2. 565 tracks in
sequences have no points in any channel.

The game's files have between a fifth and one point per picture at 30 pictures per second.

## 4. How close is close enough

The rules above, worked out on their own, against the present program: every animation on its own skeleton and every
sequence in every model, played from begin to end at 30 steps a second, 14 million comparisons. `[seen]`

| | Usual difference | Largest |
|---|---|---|
| Place, in game units (about 70 to a metre) | 0.0000005 | 0.00012 |
| Turn, in degrees | 0.000002 | 0.003; for kind 3 0.6, once: there the present program rounds roughly |
| Size | 0 | 0.0000002 |
| Number | 0 | 0.00002 |
| Along a curve | 0.0001 units, 0.00001 degrees | 0.4 units; the turn can be anything where the curve stops or stands upright |

So normal rounding in single precision stays far below what anyone sees. Limits for a new part:

| | Limit |
|---|---|
| Place | 0.001 units; the root 0.0005 |
| Turn | 0.05 degrees; for kind 1 0.14 where two keys lie over 90 degrees apart, 0.84 over 120 and 2.5 over 150; 1 for kind 3, and 7.5 over 90 |
| Size, numbers | 0.0001 of the range of the track |
| Along a curve | 0.5 units. Sparks and butterflies, nobody measures them |
| Yes or no | the same |

The present program hands out turns that are up to 0.04% too short or long and repairs that later. A new part gives them
at length 1; compare directions, not the four numbers.

## 5. The clock of an animation

Everything here and in chapter 6 is `[seen]` in the 14 recorded plays of `play/`, unless it says otherwise. The rules below,
played again on their own, give the same poses within 0.000005 units and 0.009 degrees, and the root within 0.0001 units.

- **Starting.** An animation has a begin (always 0 in the game's files) and an end. Its own time is
  `(now + offset) · speed`. Speed is always 1 in the game. When it is started afresh, its own time is 0 **at the first step
  after the start**, not at the moment of the start itself.
- **Loop:** own time is brought between begin and end by whole rounds. Exactly at the end it is the end; past it, it goes on
  from the begin with what was left over. So a step never loses time at the seam.
- **Clamp:** past the end it stays at the end, for as long as the animation is on. It does not stop by itself.
- **The game changes the offset every step.** That is how walking speed and attack speed work: a person at speed 1.3 gets
  0.3 step extra each step. The part must let the caller read and set the offset at any moment, also while blending.
- **A whole round off the offset is no way back.** At the end of nearly every round of walking the game takes the length of a
  round off it. Own time, clock and offset together, then goes back by whole rounds of the loop: the root goes on as if
  nothing happened, and no text key comes by again. A step ahead is a real one, however long. `[seen]`
- **An offset set between the start and the first step** says where the animation begins. The game does so when it loads a
  save. `[seen]`
- Started again without "afresh", an animation goes on where it was when it was stopped. `[code]` Doors and models with
  one animation use this.
- Own time in a double or as a count within the round: after hours of play a clock in single precision gets coarse. The
  game sets its clock back now and then and then shifts all offsets by the same amount.

**Controllers that run by themselves** (flames, water, flags; no sequence): own time is `clock · speed + phase`, brought
between begin and end by the same loop and clamp, with one difference: in a loop, exactly at the end, it is at its **begin**,
where an animation is at its end `[seen]`. The phase matters, it keeps torches from flickering together. With
`since: start` in the file such a controller is off until the game starts it, and its clock then counts from that moment.
A file may ask for "there and back" or for backwards; no file of the game does. `[code]` for this paragraph's last half

## 6. Several animations at once

### 6.1 States

| State | Weight factor `s` | Ends |
|---|---|---|
| on | 1 | when it is stopped |
| fading in (ease) | `e` goes from 0 to 1 | becomes on |
| fading out (ease) | `e` goes from 1 to 0 | is off, and leaves every bone in that same step |
| changing to (part of a pair) | the weight itself goes from 0 to 1 | becomes on |
| changing from (part of a pair) | the weight itself goes from 1 to 0 | is off |

All go in a straight line over the given length, counted from the first step after the call. A step at or past the end
is the first with the new state; a step within 0.0001 s of the end counts as past it, so that rounding does not decide. Length
0 means at once. The present program has no such margin, so there the last digit decides in which of two steps a change ends.
Nothing may hang on that: a comparison leaves that one step out, and from the next step on both must be at the same place. `[seen]`

`e` and the weight are two different things: 6.2 counts them differently.

### 6.2 How much each animation counts, bone by bone

An animation has a priority for each track, 0 to 127; 255 means "the one given at the start", and the game always gives 0.
When a file is loaded, `Bip01 NonAccum` gets the priority of `Bip01`. For one bone, take the animations that have a track for it:

1. **One animation:** it counts fully, whatever its weight or `e`. So an attack that fades in on an arm that nothing else
   moves is there at once.
2. **More:** let H be the ones with the highest priority, N the ones with the next priority that occurs, E the largest `e` in H.

       share of one in H  =  E · weight · e
       share of one in N  =  (1 - E) · weight · e,  or 0 when H has more than one
       all others         =  0

   and divide by the sum, so that the shares together are 1.

What follows from that: a full animation of higher priority hides the lower ones completely. One of higher priority that fades
in over a full lower one counts for `e² / (e² + 1 - e)`: it starts slowly and catches up. Two of the same priority of which one
fades in while the other fades out (a cross-fade) share in a straight line.

This curve is free: a smoother one is welcome (chapter 1), as long as it starts at 0, ends at 1 at the same moment, and an
attack counts fully by its `Hit`.

### 6.3 Mixing the values

- Place and size: the average by share, over the animations that say something about it.
- Turn: bring each to length 1, flip the sign of one that points away from the sum so far, add up by share, bring to length 1.
- Yes or no: the one with the largest share wins. `[code]`
- What none of them says anything about stays as it was on the bone.
- An animation that has a share of 0 need not be worked out.
- The game sometimes asks for the pose between a start and the first step after it. The new animation then does not count yet.
  When it has the highest priority on a bone, say nothing about that bone, so that it stays as it is. `[seen]` in the game

### 6.4 The ways to go from one animation to another

The game uses four:

1. **At once:** stop the old one with length 0, start the new one with length 0.
2. **Cross-fade:** the old one fades out and the new one fades in over the same length. Both keep running.
3. **Matched change,** for walking and running. Both animations have text keys that begin with `m:`, such as `m:L` and `m:R`:
   the moments a foot comes down. The new one starts at the moment that matches the old one: between the same two marks, at
   the same share of the way. From then on the new one runs at its own tempo and the old one follows it, matched again every
   step, so the feet of both come down together. The weights change in a straight line (states "changing to" and "changing
   from"). Marks match by their full text without regard to capitals. Between the last mark and the first one the way goes
   over the seam. Used when both have marks with the same first letter behind `m:` and the same number of tracks; 739 such keys
   in the game's files.
4. **From a frozen pose:** the pose as it is now, frozen, changes to the new animation, which **stands still at its begin until
   the change is over** and then starts to run. If it is stopped with a length before that, it fades out **standing still**; it
   does not begin to run. Stopped at once, it is off, and a later start is a start like any other `[seen]`. Used when nothing was playing in that part of the body, or when a change
   comes in the middle of another.

The usual length is 0.1 s. A text key `Blend: N` in one of the two gives N pictures of 1/30 s instead; the larger of the two
counts. `[code]`

## 7. The root

`Bip01` moves a person or creature through the world. The part does not put that movement in the bone as an ordinary value: it
adds up how far the root went. `[seen]`

- Each step: for every animation that counts for the root, the way from its root's place at the step before to its place now.
  Average by share, add to the total. Over the seam of a loop: the way to the end plus the way from the begin.
- In no animation of the game does the root turn `[seen]`; turning left is a turn of the bones below it. For a mod that does
  turn it: add the turn in the same way, and take a way forward in the direction the root has now. `[code]`
- An animation that was stopped and is started again counts its way from nothing. Do not go on from its last place.
- The caller sets the root's place back to nothing whenever it likes, takes the total, and moves the character by it. Walking
  speed for the AI comes from the root as well: the place at the end minus the place at the begin, divided by the length. `[code]`
- The up and down of walking is not in the root but in its child, `Bip01 NonAccum`.

Two flaws of the present program, both `[seen]`; **the new part should not copy them:** in the first step after a second
animation joins on the root, and in the step where one leaves, the root does not move at all. At 60 pictures a second that
costs a walking person about 2 units per change and a running one 5 to 6. And the very first step of a character that starts with two animations at
once jumps to the average of their places. The right rule is simply: a new animation starts to count its way at the step it
joins, and the others go on.

This makes the way slightly longer than now, by those 2 to 6 units per change (3 to 8 cm). It is one of the few exact things where the
new part may differ; the comparison in the game shows it apart.

## 8. Text keys

A moment and a text, sorted by moment, always within the animation. The part keeps them, finds one by its text, and tells which
were passed in a step. It gives them no meaning, except `m:` (6.4).

| Text | In animation files | What the game does with it |
|---|---|---|
| `start`, `end` | all | begin and end |
| `Enum: Left`, `Right`, `BackLeft`, `BackRight` | 2,123 | a footstep of that foot |
| `m:...` | 739 | see 6.4 |
| `Hit` | 564 | the moment a weapon or spell strikes |
| `Sound: name`, volume, pitch | 465 | plays a sound |
| `Blend: N` | 417 | length of the change, 6.4 |
| `Enum: Attack`, `Idle`, `Aware`, `Death`, `Equip`, ... | 890 | a creature's voice, sounds of weapons |
| `a:` | 194 | from here an attack may go over into the next |
| `Attach`, `Detach`, `Hold`, `Release` | 179 | a weapon goes to the hand or the back; the bow |
| `-objRatio ...` and the like | about 65 | nothing, left by the exporter |

One key may hold several lines, separated by `\r\n`: each line counts. Capitals do not matter. `[file]`, and `[code]` for the
last column

**Passed in a step.** For persons and creatures: those with `last < moment <= now`, and over the seam of a loop those with
`moment > last` or `moment <= now`. For other models: `last <= moment < now`, over the seam `moment > last` or
`moment <= now`. `[code]` Each key must be told once per round, never twice and never skipped, however long the step is.
A step longer than a whole round tells each key once.

## 9. What the game asks

Said as wishes, not as an interface; choose your own shape.

- Read an animation from the reader's data (`models`) once, share it between all characters, never change it.
- Per character: a set of up to about 6 animations at once (five parts of the body and one frozen pose), each with offset,
  weight, state and length. All of that can be read and set, because saves hold it: offset, state, own time, the place
  where it stands still. `[code]`
- Bind tracks to bones by name, once, and again when a character's equipment changes. A track whose bone is missing is skipped
  quietly; bows, arrows, tails and bridles are often missing. `[code]`
- Give a pose as plain arrays: place, turn, size per bone, and which of them are said. The caller writes it to the skeleton.
- Two moments of asking per step: first only the root, later all other bones and only for characters in view. `[code]` So root
  and pose must be separate questions about the same step, and a character out of view costs next to nothing.
- Several characters at once on several threads.
- Numbers for other things (face shapes, colours, texture places, visibility, particles) in the same way as bones: a list of
  answers, the caller puts them where they belong. What a track steers stands in the file as a node, a property, a
  controller, and two names; hand those on untouched.
- Values of a face's first shape: with "relative" shapes the first counts fully, always. Shapes with a share between
  -0.001 and 0.001 are left out. The part need not do the adding of shapes itself. `[code]`

**Time now,** `[seen]` on an Apple M-series while other work was running, so only the order counts: 3 to 6 microseconds per
character per step for one to three animations over about 55 to 70 bones. A new part may take as long; faster is welcome
but not the goal.

## 10. Not part of this

The faces and lips of people (they come from another system), hair, ragdolls, the turning of a head to someone, and the
choice of which animation to play. The game does those itself, before or after the part.

## 11. Softer changes between movements (new behaviour)

**The present program does not do this.** It is new, off unless asked for, and from the describing side
(`SOFT-CHANGES.md`, draft 2, 2026-12-25). The measurements in it are of the present program `[measured]`; the rest is a
choice.

Now, when a movement changes, the bones go in a straight line from the old pose to the new one in 0.1 s. They start and stop
with a jolt, and a blow stands still during that tenth. With this option the new movement is in charge at once, and the
**remainder** (the difference between what was last shown and what the new state wants, with the speed that was in it) runs
out smoothly on top of it.

### 11.1 What stays exactly the same, with the option on or off

- States, own times, offsets, marks, text keys and what `Get` tells. A blow that waits at its begin during the change
  still waits, so its `Hit` comes at the same moment.
- The root: its way and its turn, with the shares of chapter 6.
- Yes or no, numbers and points (faces, colours, what is visible).
- With the option off: every answer, to the last digit.

### 11.2 What changes

1. **What a bone aims at.** While a change goes on: the pose as if the change were already over. What fades in counts fully,
   what fades out no longer counts, a frozen pose does not count. Priorities are as in 6.2.
2. **When a remainder begins.** When what a bone aims at changes because something was started, stopped or changed. Bones
   for which nothing changes keep their own pose exactly: an attack with the arms does nothing to walking legs.
3. **What it is.** For place, turn and size: the last shown pose against the aim at that moment, and the difference in speed
   between the two, from the last two shown poses. Turns go the short way round.
4. **How it runs out.** From that difference and that speed to nothing, without a jump in the pose or its speed at the
   begin, and without one in pose, speed or acceleration at the end. At the end it is exactly nothing.
5. **How long.** The length of the change of today, times a factor: 1.5 unless told otherwise, 1 to 3. A change with length 0
   stays at once. An animation with a `Hit` has no remainder left at its `Hit`: shorten it when needed. More below.
6. **A new change while a remainder still runs:** begin again from what was last shown, remainder included. Remainders do
   not pile up. The new one takes no less time than point 5 says for everything that still fades, also what began to fade
   earlier.
7. **Growing.** A fast bone first goes on a little, so its remainder grows before it shrinks. Limit the speed taken along so
   that it grows at most 15 degrees (or 5 units).

**How long, for each bone.** The factor times the longest time that a fade or change of today still goes on for this bone,
seen from the moment the remainder begins. Every animation that has a track for the bone and still fades in or out counts,
with what is left of its time:

- also when its fade began in an earlier step;
- also when another animation with a higher priority was over it in the last shown pose, or is over it now.

The `Hit` of point 5 still cuts it short. A change of length 0 with nothing else fading stays at once.

Why: in a fight a block of 0.2 s fades out while a blow starts with a change of 0.023 s. Today the block has the higher
priority on the shield arm, so that arm takes the whole 0.2 s. It must take as long here, also when the block stops one step
before the blow, or a block hit was shown over it. The largest turn of the left upper arm in one step of 1/60 s, in degrees
`[measured]`:

| Order | Now | With 0.023 s only | With this rule |
|---|---|---|---|
| block stops and blow starts in the same step | 12.6 | | 10.0 |
| a block hit was shown one step first | 12.6 | 38.8 | as the first |
| the block stops one step before the blow | 12.1 | 38.8 | as the first |
| no block that fades (stopped with 0) | 51.1 | 38.8 | 38.8 |

### 11.3 When there is no remainder

- No pose was shown before, or the last one is over 0.1 s old on the clock (off screen): take the aim at once.
- The clock stands still or was set: no time passes for a remainder either. Speeds count in clock time, so 30, 60 and 144
  pictures a second give the same curve.
- A loaded save, and a new binding for a bone that was not there before: at once.

**A bone about which the aim says nothing,** because only the old animation moved it: its aim is the pose it has at the
change, standing still. The speed that was in it runs out as a remainder, so it comes to rest instead of halting. It goes on a
little and comes back. After that nothing moves it, as in 6.3.

### 11.4 What the game asks for

- One setting for each character: the factor, 0 is off. It may change at any moment.
- Both poses, with and without the remainder, can be asked for after the same step. Whether a blow hits is worked out
  without it.
- Nothing extra while no remainder runs, except keeping what was last shown.
- First person gets the same treatment.

### 11.5 What it should bring

The largest jump in turning speed of any bone in one step of 1/60 s, in degrees a second, the middle of 952 changes as the
game does them. "Movement alone" is what the new movement has by itself, such as a foot that comes down. `[measured]` for
the present program; the columns with a remainder were worked out over the measured poses.

| Change | Now | Remainder of 1.5 times | 2 times | Movement alone |
|---|---|---|---|---|
| stand to walk | 783 | 541 | 541 | 541 |
| walk to stand | 426 | 200 | 124 | 3 |
| run to stand | 711 | 364 | 218 | 3 |
| walk to run | 934 | 1009 | 1009 | 1009 |
| run to walk | 717 | 452 | 466 | 433 |
| standing, a blow starts | 1011 | 538 | 515 | 515 |
| standing, a blow is over | 312 | 111 | 80 | 0 |
| standing, a block starts | 611 | 259 | 145 | 2 |
| creature, stand to walk | 502 | 233 | 184 | 165 |
| creature, walk to stand | 477 | 223 | 162 | 31 |

At 1.5 half of the difference is gone after 83 ms, just as now. At 2 it is 117 ms, and a blow or a block would feel later.
From walking to running is not softer: the jolts there belong to running itself.

### 11.6 When it is right

1. Off: every comparison of today, unchanged.
2. On: own times, text keys and the root's way equal to those with it off.
3. No change more than 5% above the largest of "now" and "movement alone".
4. At every `Hit` the pose with and without the remainder is the same within the limits of chapter 4.
5. 30, 60 and 144 steps a second: the shown pose at the same moment within 1 degree.
6. A block that ends and a blow that starts, in the first three orders of 11.2: no step of either arm larger than now.
7. How it looks is for the maintainer to say.

## 12. The named animations of a thing

Added on 2026-12-26 from the describing side ("page 3", with a recording of two doors and two levers). Doors, gates,
traps, levers, chests, statues, spell effects and the 3D things in menus have animations with a name in their own model.
All of chapters 5, 6 and 8 holds for them; this chapter is a small layer above it: by name, one at a time, and it ends
by itself. `[counted]` is over all 9,606 models of the game. What has no mark was read by the describing side and not
measured.

### 12.1 What there is `[counted]`

- 554 models have named animations, 1,028 together: 271 have one, 212 two (such as `Open` and `Close`), 71 three to
  twelve.
- 816 play once and 212 loop. All begin at 0, with speed 1 and weight 1. The shortest takes 0.033 s, half of them less
  than 2 s, the longest 2,317 s. The largest moves 294 things at once.
- No model has two names that differ in capitals only, but the files write both `Idle` and `idle`. So a name is found
  without regard to capitals. A name that is not there is no error: nothing happens, and the caller hears so.

### 12.2 Playing one

1. **Play NAME:** everything else on the thing stops at once, in the pose where it is, and NAME starts from its begin,
   also when it was playing itself. At the first step after the call it is at its begin. What only the old one moved
   stays where that left it.
2. **Play NAME over a length:** the thing changes from the pose that it has now. NAME stands at its begin until the
   change is over, and runs from the step in which it is. `[seen]` With 0.10 s and 0.50 s its own time is 0 for the
   whole of it.
3. **Go on with NAME:** from where it was when it was stopped.
4. **Stand at the begin or the end of NAME:** the pose is there without a step. Nothing plays afterwards and no text key
   is told. At the end counts as "NAME was the last to finish".
5. **Stop everything.** The pose stays.

The scripts of the game leave an animation called `Idle` alone when they play another one, so the caller can say which
one stays. The two share as in chapter 6.2.

### 12.3 The end

- A loop never ends by itself. One that plays once ends at the first step at which its own time is at its end or past
  it: the thing has the pose of the end exactly, the text keys up to and with the end are told, and then it is off.
  `[seen]` for the own time. The present program notices the end one or two pictures later.
- The pose stays for good. It is worked out once, so nothing moves by rounding later.
- The caller hears of the end once, with the name. The name of the last one to finish is kept until another finishes.
  One that is stopped before its end does not count.
- When nothing plays, a step costs nothing.

### 12.4 The clock

- All things in the world share one clock, and things in a menu have one of their own that goes on while the world is
  paused `[code]`. A step at the same clock changes nothing and tells nothing. `[seen]`
- Everything in the neighbourhood is stepped in every picture, also what nobody sees `[seen]`: work out a pose only when
  somebody asks.
- A thing that was not stepped for a while catches up at its next step, and each text key in between is told once.
- The clock may go back by an amount for all. The game does that when it passes 16,384 s.

### 12.5 Saves

`[seen]` A door and a lever that were moving, saved and loaded, were where they had been in the save and ended on time.

- A save holds the name of the last one to finish, and for each one that plays its name, its offset against the clock,
  its state, its own time and where it stands still. After loading, one step at the clock of the save gives the pose
  again, within 0.001 units and 0.01 degrees, and tells no text key.
- First the thing stands at the end of the last one to finish, then those that played are set. Where the two move one
  bone, the one that plays wins. A name that the model does not have is skipped.
- Whole rounds may be taken off a loop that ran for hours, but 300 s of its past stay.
- **Particles need a past.** After a load the caller steps from `clock - past` up to but not with the clock, where
  `past` is the own time, at most 300 s, in steps of `past / 20` but at least 1/60 s. What is yes or no must be right in
  those steps; poses are not needed.

### 12.6 One body that two clocks move

A horse has an animation that also moves bones of its rider, who has some of their own, each with a `Player` and a
clock. For one bone: put the animations of both together, take the highest and the next priority of all of them, and
give each its share as in chapter 6.2.

### 12.7 Cases

T is the clock at the first step after the call, and steps are 1/30 s unless it says otherwise.

| # | What | Must give |
|---|---|---|
| 1 | `Open`, once, 2 s | own time 0 at T, 1 at T+1, 2 at T+2; ends in that step, told once; at T+100 the pose of the end, to the last bit |
| 2 | the same with steps of 0.7 s | 0, 0.7, 1.4, then exactly 2 and ended |
| 3 | one step of 50 s after the first | the pose of the end, all text keys once and in order, ended |
| 4 | at T+1 `Close` (1.5 s) | the begin of `Close`; what only `Open` moves stays; `Open` never counts as finished |
| 5 | `Open` again at T+1 | own time 0; ended once, 2 s after that |
| 6 | a loop of 3 s at T+3,000,000 | at its begin or end, within 0.001 s; no end told |
| 7 | `Forward` over 0.5 s from another pose | half-way after 0.25 s; own time 0 until T+0.5; 1 s later 1 |
| 8 | stand at the end of `Open`, without a step | the pose is there; no text key; the last to finish is `Open` |
| 9 | stopped at 0.8, "go on" 10 s later | 0.8 at the first step |
| 10 | 100 steps at one clock | one pose, text keys only in the first |
| 11 | played, its first step, then none for 5 s of 2 s, then one | ended, all text keys once |
| 12 | saved at 1.2 of 2, set on a fresh thing at clock 0 or 9,000 | the same pose; it ends 0.8 s later |
| 13 | the clock goes from 16,384.01 to 512.01 at 0.6 | 0.6 stays, no text key twice, the end after 1.4 s more |
| 14 | a name in other capitals; a name that is not there | plays; nothing changes and the answer says so |
| 15 | an animation of one picture, 0.0333 s | ends at the next step or the one after it, never in none |
| 16 | 10,000 things of which nothing plays | less than 0.05 ms a step together |

## 13. What moves by itself

Added on 2026-12-26 from the describing side ("page 4", with a recording of candles, a torch and a fire). A flame, a
waterfall, a beam of light, blood that sprays: values that change with the clock, without a named animation. One such
value is called a **mover** here. Its own time is that of the last paragraph of chapter 5. What has no mark was read by
the describing side and not measured.

### 13.1 What there is `[counted]`

6,140 movers in 9,606 models. All have speed 1, and none goes backwards or there and back, but mods may have all three.

| What it changes | Movers, models | How it runs |
|---|---|---|
| place, turn and size of a bone | 3,509 in 92 | 2,016 have no value and never do anything; nearly all others play once, as the pose before any animation; 3 follow a curve |
| shift, turn or size of a picture on a surface | 86 in 43 | 38 loop; 35 have length 0; 11 count from their start (blood) |
| the colour of a surface | 54 in 27 | 30 have length 0, one loops, the others play once |
| which picture of a row is shown (flames) | 34 in 19 | all loop, 0.1 to 1.15 s |
| whether it is seen | 48 in 11 | once, 0.03 to 4.2 s |
| how see-through it is | 15 in 14 | 14 have length 0 |
| the shares of shapes | 68 in 66 | once, 0 to 3.3 s |
| particles: on or off, how many, how fast | several hundred | the part `particles` asks the time and the value here |

So most do their work once, in the first step, and never again.

### 13.2 On, off and since when

- **By the clock:** own time = clock · speed + phase, also at the very first step. Two of the same run together.
- **Since its start:** off until the caller starts it. The first step after that is moment 0 plus the phase. A start may
  be given a moment on the clock; then it counts from there.
- **Stop:** the value stays. Started again, one that counts from its start begins at 0, and one by the clock is where
  the clock says.
- **Off and on without a start:** one that counts from its start has run on in between.
- **How long an effect lasts:** the longest `end - begin` of all movers of a thing; without movers there is no answer.
- **Flames do not flicker together:** the caller draws a number for each flame and sets it as the phase of all its
  movers. `[seen]` Own time = clock + phase, brought within the length, to 0.0002 s.
- **The clock set back by an amount for all:** every mover stays where it is, also those by the clock. So the amount is
  kept. `[seen]` for flames, when a save was loaded.

### 13.3 What the value does

- A track that says nothing: nothing is told, not even in the first step.
- Number of a picture: value + 0.01, rounded down; at most the last one; a value below 0 gives the last one too.
  `[code]`
- Colours: each of the three between 0 and 1. How see-through something is, is not limited.
- Place on a picture: five separate numbers (shift to the side, shift up, turn, size to the side, size up). A mover
  changes one.
- Bones: place, turn and size apart, and only those that are said.

### 13.4 Shapes

A shape in rest and a number of differences, each a list of as many points as the surface has. `[counted]` 173 surfaces,
1 to 13 lists each, of 4 to some 2,300 points.

- New place of each point = first list + the sum of share · difference. The first always counts fully.
- A share between -0.001 and 0.001 counts as 0; above 1 and below 0 it counts as it is. One whose track says nothing
  keeps its last value, and that is 0 before any.
- Where new surface directions are asked for: for each point the sum of the directions of its triangles, made length 1.
- When no share has changed since the last time nothing is added up, and the caller hears so.

### 13.5 One step for many

The caller gives the clock and hears which movers have another value than at the last step. The same clock, or another
one with the same own time, gives nothing. The first step of a mover that has a value always tells it. Things on several
threads at once, each thing on one thread.

### 13.6 Cases

| # | What | Must give |
|---|---|---|
| 1 | loop of 3.3 s, from 0 to -1 in a straight line; clock 1,000 | own time 0.1, value -0.0303 |
| 2 | the same at 3.3 and at 6.6 | own time 0 |
| 3 | clock 16,000 | own time 1.6 within 0.001 |
| 4 | 10 pictures in 0.5 s; phases 0 and 0.25 | always 5 pictures apart |
| 5 | 2.995, 2.98, 9.7 and 57 of 10 pictures | picture 3, 2, 9 and 9 |
| 6 | since its start, once, 0.9 s; steps at 100.0 and 100.1; started; 100.2, 100.65, 101.2 | nothing, nothing, 0, 0.45, 0.9; then nothing |
| 7 | started again at 105, step at 105.03 | 0 |
| 8 | once, length 0 | its value in the first step, and never again |
| 9 | colour 1.4, -0.2, 0.5 | 1, 0, 0.5 |
| 10 | off at 1.0 of a loop of 5 by the clock; on again 1.5 s later | 2.5 |
| 11 | rest (1,0,0), differences (0,1,0) and (0,0,2), shares 0.3, 0.5, 0.0005 | (1, 0.5, 0) |
| 12 | the clock from 16,384.2 to 512.2 at own time 0.45 of case 6 | 0.45 stays |
| 13 | 5,000 movers at rest and 300 loops, one step | less than 0.05 ms; tells exactly 300 |
