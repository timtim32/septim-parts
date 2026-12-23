# Animation

Says what every track of an animation is at a moment: the place, turn and size of a bone, a number, a colour, yes or
no, or a way along a curve. It reads no files: the caller hands over plain data.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open, and what the code does meanwhile.

Built so far: the value of a track (chapters 2 to 4). The clock, blending, the root and text keys (chapters 5 to 9)
come next.

## Use

```cpp
#include "septim/animation/Animation.h"

using namespace septim::animation;

AnimationData data; // filled from the file
PoseTrack bone;
bone.size.fixed = 1.0f;
bone.place.kind = static_cast<KeyKind>(kindInFile);
bone.place.keys = ...;
data.tracks.push_back(bone);

// Once for each animation, on any thread. The data is not needed afterwards.
std::string error;
const std::optional<Animation> animation = Animation::Make(data, error);
if (!animation)
    Log(error); // "track 3: keys that are not in order of time"

// As often as you like, from any number of threads:
const Pose pose = animation->PoseAt(track, seconds);
if (pose.hasPlace)
    ...
```

- **What a track does not say** is not the same as 0: look at `hasPlace`, `hasTurn` and `hasSize`. The number that the
  files write for "nothing" may be handed over as it is. For yes or no the caller leaves `fixed` empty where the file
  has 2.
- **Yes or no** can be asked in two ways. `YesNoAt` says what holds now. `YesNoSeen` also tells what came and went
  since the last question, for the tracks that start and stop particles.
- **Damaged data** gives an error and no animation. Every moment gives an answer, also one that is no number.

## Design

- `Animation` never changes after it was made. All its numbers lie in one row in memory; a track only says where its
  own begin. A question allocates nothing.
- What can be worked out beforehand, is: the slopes of keys with tension, continuity and bias, the helpers and the
  signs of turns, and the length along a curve. So there are four ways left to go between keys: a step, a straight
  line, a cubic and a bent turn.
- Calculating is in doubles and the answers are floats. The wildest numbers a file can hold stay far from the largest
  double, so nothing in between can overflow, and answers are kept within the range of a float.
- A turn goes at nearly even speed, in the way of J. Blow. That is cheaper than truly even speed, and what the present
  program does.
- A curve is cut into 16 steps for each of its pieces, to know the length up to there. Within a step the speed is taken
  to go in a straight line.

## How close it is

`animation_compare FOLDER` works out every moment that was measured with the present program and compares. `ten` are
the 14 files of the test set at 60 pictures a second, `all` is one in 40 of all animation files, at 17 moments each.
Nothing is beyond a limit of chapter 4.

| | Largest in `ten` | Largest in `all` | Limit |
|---|---|---|---|
| Place, straight | 0.00013 units | 0.00003 | 0.001 |
| Place, other kinds | 0.00001 units | 0.00002 | 0.001 |
| Turn, straight | 0.00002 degrees | 0.00002 | 0.05 |
| Turn, splines | 0.00003 degrees | 0.00011 | 0.05 |
| Turn, three angles | 0.00018 degrees | 0.00002 | 0.05 |
| Turn, tension, continuity and bias | 0.002 degrees | 0.015 | 1 |
| Size | 0.0000003 | 0 | 0.0001 |
| Numbers | 0.00002 | 0.0000006 | 0.0001 of the range |
| Along a curve | 0.008 units, 0.1 degrees | none in it | 0.5 units |
| Yes or no, and what a track says at all | the same | the same | the same |

That is 124,000 values in `ten` and 171,000 in `all`. The made-up tracks in `tests/cases` are compared in the
tests. There is one difference on purpose: before its first key a track holds the first value, as chapter 2 asks.

Sixty made-up bones, half with straight turns and half with packed splines, take 1.6 microseconds on an Apple M-series,
while other work was running.
