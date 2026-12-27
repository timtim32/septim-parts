# Moving models

From the animations in a model file to those that [animation](../animation) plays: the named ones of a thing, such as
"Open" of a door, what moves by itself, such as flames and banners, and the animation files of persons and creatures.

[models](../models) and [animation](../animation) do not know each other, and each can be built and used alone. This
part knows both, and [core](../core) for places. It has no page of its own: what the values in a file say stands in
[models/FORMAT.md](../models/FORMAT.md), and how they are played in [animation/BEHAVIOUR.md](../animation/BEHAVIOUR.md),
above all in chapters 12 and 13. [QUESTIONS.md](QUESTIONS.md) says what is open.

## A thing

```cpp
#include "septim/moving-models/Moving.h"

using namespace septim;

// Once for each model. It can be shared by all things with that model, on any thread.
moving_models::Report report;
const auto door = moving_models::MovingOf(*model, report);

// For each thing. Leave out the one of which `named` or `movers` is null: the model has none then.
animation::Thing thing(door->named);
animation::Movers movers(door->movers);
thing.Play("Open");

// Each picture:
thing.Step(clock);
movers.Step(clock);
const std::vector<core::Placement> places = moving_models::PlacesOf(*door, &thing, &movers);
```

`places` has one for each node of `door->tree`, in the model. Which node a shape, a body or a mark is, `tree.NumberOf`
says:

```cpp
for (const models::PlacedShape& s : models::ShapesOf(*model))
    Draw(s, places[door->tree.NumberOf(s.shape)]);
for (const models::SolidBody& b : models::SolidsOf(*model))
    Move(b, places[door->tree.NumberOf(b.on)]);
```

- **`values`** are all other things that an animation changes: whether a node is seen, how solid and of which colour a
  surface is, where its picture lies and which one it is, the share of a shape, and what sources of particles do.
  `Thing::Values` gives them in this order, and `Steered` says what each belongs to. `SeenOf` works out what is seen.
- **`Between`** is for who steps the world in steps of a fixed length and draws in between.
- **Something that repeats without a phase** starts everywhere at the same moment: all candles of a room flicker alike.
  For another start for each, call `Movers::SetPhase`.

## A person or a creature

```cpp
const auto skeleton = moving_models::MovingOf(*skeletonModel, report);
const auto walks = moving_models::AnimationsOf(*animationFile, report); // Mostly one.
player.Start(player.Add(animation::Bind(walks[0], skeleton->layout)));
player.Step(clock);
player.Poses(poses.data(), poses.size());
const auto places = moving_models::PlacesOf(*skeleton, poses.data());

models::Skin skin; // How the corners hang on the bones: septim/models/Skins.h.
models::SkinOf(*bodyModel, shape, skin, error);
```

- Which files belong to which skeleton no file says: in the game they stand in the folder of the skeleton or below it.
  `[file]`
- **The shapes of a head or a bow** are values of the model that has them, not of the skeleton. Put the values of both
  behind each other in one `Layout`.
- `CountMissing` says what an animation steers that the layout does not have. That is no fault: the walk of a person
  also moves a tail.

## Nothing is left out in silence

`Report::leftOut` counts by kind and by reason:

- `HoldsNoValue`: it only says how something is done, such as `NiPSysUpdateCtlr`, or it waits for a named animation.
- `NotTaken`: it has a value that this part or `animation` cannot play yet. These are: looking at another node, going to
  and fro in a named animation, a named animation that moves the top of its model, a sequence older than 10.1.0.106, a
  second track for the same thing, and flags or kinds that are not known. What goes to and fro is played round and round
  meanwhile, and what has a flag that is not known goes by the others.
- `NotThere`: it steers what the model does not have.

`Report::faults` says in words what is damaged. The rest of the model is taken all the same: one bad track leaves the
other tracks, and one bad animation the other animations.

## Tried on the game's files

`moving_files` in [tools/files](../tools/files) does this again. The three archives are the meshes of the game, of
Knights of the Nine and of the horse armour. `[file]`

| | |
|---|---|
| Models | 8,111, of which 6 are refused by `models`, as its FORMAT.md says |
| With something that changes | 622; taken whole: 622 |
| With named animations | 430, with 807 animations and 10,911 tracks |
| With something that moves by itself | 162, with 1,614 of them |
| Left out because it holds no value | 1,753 `NiTransformController`, 867 `bhkBlendController`, 559 `NiPSysUpdateCtlr`, 37 `NiBSBoneLODController`, 2 `NiPSysResetOnLoopCtlr` |
| Left out for another reason | None |
| Animation files | 1,843, with 1,845 animations and 125,898 tracks; taken whole: 1,843 |
| Of those, on their own skeleton | 1,370 find everything, 473 do not: 5,533 tracks of bones and 58 of values, mostly the nine bones of a tail in the files of persons |
| Skins | 1,619, with 1,933 pieces |
