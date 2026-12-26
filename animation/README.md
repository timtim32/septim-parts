# Animation

Plays the animations of the game: where every bone is at a moment, how far a character has walked, and which text keys
came by. Several animations can play at once on one character and go over into one another. The part reads no files: the
caller hands over plain data, and gets plain data back.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open, and what the code does meanwhile.

## Use

```cpp
#include "septim/animation/Player.h"

using namespace septim::animation;

// Once for each animation, on any thread. The data is not needed afterwards.
AnimationData data; // filled from the file: begin, end, loops, root, text keys, and the tracks
PoseTrack bone;
bone.place.kind = static_cast<KeyKind>(kindInFile);
bone.place.keys = ...;
data.tracks.push_back({bone, {"Bip01 Head", "", "", "", ""}, priority});
std::string error;
std::optional<Animation> made = Animation::Make(data, error);
if (!made)
    Log(error); // "track 3: keys that are not in order of time"
auto walk = std::make_shared<const Animation>(std::move(*made));

// Once for each animation and skeleton.
const Layout layout{boneNames, {}};
auto walkOnThisSkeleton = Bind(walk, layout);

// For each character:
Player player;
const Id walking = player.Add(walkOnThisSkeleton), running = player.Add(runOnThisSkeleton);
player.Start(walking);

// Each picture:
player.SetOffset(walking, player.Get(walking)->offset + 0.3 * seconds); // walks 1.3 times as fast
player.Step(clock);
const RootMotion way = player.TakeRoot(); // moves the character
const std::size_t count = player.Passed(walking, keys, most);
if (inView)
    player.Poses(poses.data(), poses.size());
```

For a door, a lever or a chest, once for each model and then for each thing:

```cpp
#include "septim/animation/Thing.h"

auto ofThisDoor = NamedAnimations::Make({open, close}, layout);
Thing door(ofThisDoor);
door.Play("Open"); // Or over a length, with "Idle" going on next to it, or GoOn, StandAtEnd, Stop.

// Each picture, for every thing in the neighbourhood:
if (door.Step(clock))
{
    for (const Thing::PassedKey& key : door.Passed())
        PlaySoundOf(ofThisDoor->At(key.animation).TextKeys()[key.key].text);
    for (const std::uint32_t ended : door.Ended())
        TellScript(ofThisDoor->At(ended).Name());
}
if (inView)
    door.Poses(poses.data(), poses.size());
```

- **A `Thing`** plays one animation at a time by its name, and one that plays once ends by itself. It keeps the pose
  where the animations left it, so `Poses` may be asked at any time, also long after the end. To change over a length
  from the pose that the model has by itself, hand that over in `PlaySettings::now`.
- **Saves of things:** `Save` and `Load`, then one `Step` to the clock of the save. For particles: `Load`, step to each
  moment that `Past` gives and ask `Values`, then `Load` again and step to the clock.
- **What moves by itself**, such as flames, water, light and blood:

  ```cpp
  #include "septim/animation/Movers.h"

  auto ofThisTorch = MoverList::Make(movers); // Once for each model, with the numbers of each controller.
  Movers torch(ofThisTorch);
  torch.SetPhase(flame, drawnNumber); // So that flames do not flicker together.
  // Each picture. It only tells what has another value.
  for (const std::uint32_t mover : torch.Step(clock))
      Put(mover, torch.ValueOf(mover));
  ```

  `PictureOf`, `ColourOf` and `PicturePlace` say what a value means. When the game sets its clock back, call `ShiftClock`
  for every `Movers`. Movers that are made later run together with the older ones after the same call with the sum of all
  amounts so far.
- **Shapes of a surface:** `ShapedSurface` in `Shapes.h` adds them up, with the shares from a mover or an animation, and
  does nothing when no share has changed.
- **A rider and the horse:** `rider.PosesWith(horse, ...)` puts the animations of two Players together, bone by bone.
- **One track without a Player:** `Animation::PoseAt`, `NumberAt`, `PointAt` and `YesNoAt` give its value at any moment.
- **To go from one to another:** `Start` and `Stop` at once or over a time, `CrossFade`, `MatchedChange` for walking and
  running, and `ChangeFromPose`. `ChangeLength` gives the length that the text keys ask for.
- **A start counts from the next step.** In between, `Poses` says nothing about a bone where the new one counts most. To
  start exactly at a moment, step to the same moment again; otherwise a start is as late as the next picture.
- **The offset:** whole rounds of a loop may be taken off it at any step; that is no way back. Set between `Start` and the
  first step it says where the animation begins, as after loading a save. So give the share for walking faster only from
  the first step on.
- **Softer changes** (chapter 11, off by default): `player.SetSoftChanges(Player::SOFTER)`, and draw what `ShownPoses`
  gives instead of `Poses`. `Poses` is then the pose without what is left of a change: use it to see whether a blow
  hits. Call `ShownPoses` after each step in which someone sees the character; it is not `const`, so not from two
  threads at once. Give `ChangeFromPose` the pose as it is shown. With `SetSoftChanges(0)` both give the same as ever.
- **The root** is the bone that the file names, so fill `AnimationData::root` from the file. For a horse that is
  `Bip02`, and `Bip01` is the place of the rider.
- **Text keys of models:** the present program only tells them while an animation is fully on. For that, look at the
  `state` that `Get` gives.
- **Saves:** `Get` and `Set` hold everything about an animation, also in the middle of a change. After loading, step
  once to the moment of the save. Only the frozen pose itself is not in it.
- **When the game sets its clock back,** call `ShiftClock` with the same amount. It changes all offsets.
- **Threads:** share animations and bindings freely. A `Player` belongs to one thread at a time; its questions that are
  `const` may be asked by several at once.
- **What a track does not say** is not the same as 0: look at `hasPlace`, `hasTurn` and `hasSize`. The number that the
  files write for "nothing" may be handed over as it is. For yes or no the caller leaves `fixed` empty where the file
  has 2.
- **Yes or no** can be asked in two ways. `YesNoAt` says what holds now. `YesNoSeen` also tells what came and went since
  the last question, for the tracks that start and stop particles. A `Player` does that for tracks with `missesNothing`.
- **The shapes of a face** come out as numbers. Adding them up, with the first one always fully, is up to the caller.
- **Damaged data** gives an error and no animation. Every moment gives an answer, also one that is no number.

## Design

- `Animation` never changes after it was made. All its numbers lie in one row in memory; a track only says where its own
  begin. A question allocates nothing.
- What can be worked out beforehand, is: the slopes of keys with tension, continuity and bias, the helpers and the signs
  of turns, and the length along a curve. So there are four ways left to go between keys: a step, a straight line, a
  cubic and a bent turn.
- Calculating is in doubles and the answers are floats. The wildest numbers a file can hold stay far from the largest
  double, so nothing in between can overflow, and answers are kept within the range of a float.
- A turn goes over the shortest way at even speed. The present program does so only nearly: up to 0.04 degrees apart
  between keys that lie less than 90 degrees apart.
- A curve is cut into 16 steps for each of its pieces, to know the length up to there. Within a step the speed is taken
  to go in a straight line.
- A `Player` allocates only when an animation is added, or a frozen pose is handed over. A step works out the clocks and
  the root, and nothing else, so a character that nobody sees costs next to nothing.
- For each animation the own time runs on over the rounds of a loop. The way of the root and the text keys follow from
  that time before and after a step, so nothing is lost or told twice at the seam, however long the step is.
- In a matched change the foot marks are a scale: the first at 0, the next at 1, and on over the rounds. The old
  animation stays the same distance ahead on it.

- **Softer changes:** for each bone a `Player` keeps what was last shown and what is left of its change. That is 172
  bytes, 15 KB for 90 bones, and only once `ShownPoses` was asked. How fast a bone went is worked out when something is
  started or stopped, over the 1/60 s before it, so the curve does not depend on the number of pictures a second. The
  remainder is a curve of the fifth degree for the place, for the turn as its axis times its angle, and for the size.
  When it would not be gone at a `Hit`, it runs faster. It takes as long as the slowest fade that still goes on for the
  bone, times the factor, also when that fade began earlier or lies under something else.
- **A `Thing`** is a `Player` and the pose where its animations left the bones. That pose is only worked out when
  something ends or is stopped. So the end costs one pose, also for a thing that nobody sees, and after that nothing.
- **After a change over a length** a `Player` lets the new animation run from the moment the change was over, also when
  that lies between two steps. A `Thing` lets it run from the step in which it was, as the game was seen to do. So each
  start of a thing is at a step.
- **`Movers`** keeps a row of those that may still have another value. One that has done its work, has length 0 or never
  changes leaves that row after its first step, so thousands at rest cost nothing. What is told is a value that is
  another one, not only another moment: a flame of 10 pictures a second is told 10 times a second.
- **A bone that only the old animation moved** comes to rest. `ShownPoses` gives it until then, and `Poses` does not.

## Where it differs from the present program

- **The root** does not stand still for a step when another animation joins or leaves, nor jumps when two start at once.
  Chapter 7 asks for that.
- **The root during a change** takes the shares in the middle of a step, and not those at its end. With those at the end
  the way depends on the number of pictures a second: from walking to running about 2 units further at 60, and 4 at 30.
- **What is stopped while it was still fading in** fades out from where it was. In the present program every fading
  out begins at fully in, which can show as a jump. `Set` with `from` at 1 gives the old way.
- **What is stopped in a change from a frozen pose** keeps that pose in the mix while it fades out standing still, so
  that nothing jumps.
- **Text keys:** a key exactly at the moment of a step belongs to that step, for characters and for other models. An
  animation that fades out tells its keys up to the end of the change, also when that lies within a step.

## How close it is

`animation_compare FOLDER` works out every moment that was measured with the present program and compares. `ten` are the
14 files of the test set at 60 pictures a second, `all` is one in 40 of all animation files, at 17 moments each. Nothing
is beyond a limit of chapter 4. The present program does not go at fully even speed, which is all of the difference in
the largest turns: one arm between two keys that lie 158 degrees apart, and one necklace between two at 123.

| | Largest in `ten` | Largest in `all` | Limit |
|---|---|---|---|
| Place, straight | 0.00013 units | 0.00003 | 0.001 |
| Place, other kinds | 0.00001 units | 0.00002 | 0.001 |
| Turn, straight | 0.00005 degrees | 1.1 | 0.04, and up to 2.5 where keys lie far apart |
| Turn, splines | 0.00003 degrees | 0.00011 | 0.05 |
| Turn, three angles | 0.00018 degrees | 0.00002 | 0.05 |
| Turn, tension, continuity and bias | 0.059 degrees | 3.3 | 1, and 7.5 where keys lie far apart |
| Size | 0.0000003 | 0 | 0.0001 |
| Numbers | 0.00002 | 0.0000006 | 0.0001 of the range |
| Along a curve | 0.008 units, 0.1 degrees | none in it | 0.5 units |
| Yes or no, and what a track says at all | the same | the same | the same |

That is 124,000 values in `ten` and 171,000 in `all`. The made-up tracks in `tests/cases` are compared in the tests.
There is one difference on purpose: before its first key a track holds the first value, as chapter 2 asks.

Sixty made-up bones, half with straight turns and half with packed splines, take 2.5 microseconds on an Apple M-series,
while other work was running; 0.7 of that is for going at fully even speed. Measured without those 0.7, a `Player` with one such animation takes 2.5 microseconds for a step and a pose, with two
that both count for every bone 6, and with three 9. A step alone takes 0.25 to 0.6.

`animation_plays FOLDER` plays the 14 recorded plays of several animations again. These are the largest differences:

| | Place | Turn | Own time | Root, by the present rules |
|---|---|---|---|---|
| One alone, also at its end | 0.000001 units | 0.00003° | 0 | 0.00002 units |
| Two at once, by weight | 0.000001 | 0.002° | 0 | 0.00005 |
| Start and stop, at once or fading | 0.000004 | 0.0083° | 0.00000003 s | 0.00001 |
| Cross-fade | 0.000004 | 0.0067° | 0.00000008 s | 0.00007 |
| Matched change | 0.000004 | 0.018° | 0.00000006 s | 0.00005 |
| From a frozen pose | 0.000004 | 0.0083° | 0.00000002 s | 0.00003 |
| Limit | 0.001 | 0.05° | | 0.0005 |

Every state is the same at every moment that was written down. For the root the program works out the way with the rules
of the present program, its flaws and the shares at the end of a step, from what the `Player` says of itself. The part
itself comes 5 to 6 units further in a change from walking to running, 2 to 4 when an attack joins, and 9 when a third
animation cuts a change off. Two that start at once come 4 to 5 units less far, because the first jump is gone. In the
play where one change cuts off another, `from` was put at 1, as the present program does.

**Pictures a second.** The same plays at 30, 60 and 144 steps a second, each with a step at the moment of a start, give
the same poses and text keys as at 960. The root differs by at most 0.16 units at 30, 0.04 at 60 and 0.006 at
144, and only in plays with a change. Without that extra step a start is as late as the next picture, as in the present
program.

**Softer changes.** The program plays the same 14 plays once more with a factor of 1.5. The root, states, own times and
text keys are the same to the last digit, and 30, 60 and 144 steps a second are within 0.001 degrees of 960 at every
moment where the plays look. The largest jump in turning speed of a bone in a step of 1/60 s, in degrees a second:

| | Now | Softer | The movements alone |
|---|---|---|---|
| walk, attack fades in and out | 941 | 722 | 722 |
| walk, attack and block fading in | 5223 | 722 | 722 |
| cross-fade cut off by a third | 2915 | 1225 | 1238 |
| cross-fade from walk to run | 722 | 1225 | 1238 |
| matched change from walk to run | 1156 | 1209 | 1221 |
| blend from a frozen pose to run | 1238 | 1240 | 1238 |

Running jolts more than walking by itself, so a change to it can only be as smooth as running is. The other plays have
no change, or one over no time, and are the same. `animation_plays FOLDER --print 1.5` writes down both poses at each
step of any plays, to compare them elsewhere.

A block that ends while a blow with a much shorter change starts is a test of its own: whatever comes first, the arm takes
the time of the block, and no step is larger than without softer changes.

What it costs, for 60 made-up bones on an M5 Pro while other work was running, in microseconds for a step and a pose:

| | Nothing changes | A change each half second |
|---|---|---|
| before this was there | 1.5 | 1.9 |
| off | 1.7 | 2.0 |
| on, `ShownPoses` | 2.0 | 3.2 |
| on, both poses | 3.5 | 4.8 |

**Things.** `animation_things FOLDER` plays two doors and two levers again that were recorded in the running game: 16
plays and 4 loads of a save, over 711 rows. The own time is within 0.0003 s everywhere (the clock was written down to
0.0001 s), and all 20 ends are there. The part tells an end in the step itself, one or two pictures before the present
program notices it.

| What it costs, on a busy Windows PC with GCC | |
|---|---|
| 10,000 things of which nothing plays, one step | 0.005 ms together |
| a thing that loops, a step without a pose | 0.17 microseconds |
| the same, a pose of 20 bones | 1.5 microseconds |
| 5,000 movers at rest and 300 that loop, one step | 0.017 ms together |
| the same in 1,300 `Movers`, one for each thing | 0.021 ms together |

A `Thing` is 32 bytes until something is used for the first time.

**Movers.** The same program plays two candles, a torch and both rows of pictures of a fire again, 660 rows with a load
of a save in between. The own time is within 0.0002 s everywhere, also after the load, which set the clock back by 3.1 s
for all five.

What runs by itself has the right own time at all 7,047 moments of the test set, within 0.000002 seconds.
