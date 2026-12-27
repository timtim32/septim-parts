# Rules

The rules of a person: how fast somebody goes, how much he may carry, what a value is with all that magic and wounds do
to it, how skills and levels grow, what things cost, how locks, pockets and hiding work, who likes whom, and what a blow
does.

Plain numbers in, plain numbers out. No records, no world, no clock and no chance: who calls it hands in the values of a
person, the settings, and the dice. The same numbers always give the same outcome, on any thread.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do. The values of the settings were measured in the running game, and so
  were falling and swimming. **The other formulas and examples were only read by the describing side.**
- [QUESTIONS.md](QUESTIONS.md): nothing is open; our own choices.

## Use

```cpp
#include "septim/rules/Walking.h"
#include "septim/rules/Values.h"

using namespace septim::rules;

Settings settings;                          // As the game has them.
for (const auto& [name, value] : fromThePlayersFiles)
    Set(settings, name, value);             // "fJumpHeightMax", 200. False for a name that is not used here.

Walker walker;
walker.speed = WholeNow(speed, true);       // Layers: base, magic, scripts and wounds.
walker.worn = WornWeight(worn, load, carried);
const float asked = IsTooHeavy(load, strength, settings) ? 0 : RunningSpeed(walker, settings);
person.Go(SpeedInSight(asked, forward, sideways, settings)); // With the own speeds of the animations.
```

| Header | |
|---|---|
| [Settings.h](include/septim/rules/Settings.h) | All 272 settings, by name, with their kind and the value of the game |
| [Steps.h](include/septim/rules/Steps.h) | Novice to master, and luck |
| [Walking.h](include/septim/rules/Walking.h) | Weight, speed, jumping, falling, breath |
| [Values.h](include/septim/rules/Values.h) | The layers of a value, the pools, getting them back, being tired |
| [Skills.h](include/septim/rules/Skills.h) | Practice, trainers, levels |
| [Prices.h](include/septim/rules/Prices.h) | Buying, selling, haggling, things with magic, repairing |
| [Stealth.h](include/septim/rules/Stealth.h) | Locks, pockets, being seen |
| [Liking.h](include/septim/rules/Liking.h) | Liking, talking, bribes, crimes, starting a fight |
| [Blows.h](include/septim/rules/Blows.h) | Damage, armour, block, the order in which they count, staggering, arrows |

## Design

- **Every number is a setting.** `AllSettings` lists those that have a name in the game. A few numbers of the page have
  none: they stand at the end of each group in `Settings.h`, and can be changed there.
- **Faults of the old game that stay** are named at their place in the headers and in the code.
- **Falling and swimming** were measured. A fall from rest hurts from about 470 units at 60 pictures a second.
  `FallSeconds` works out the time without pictures and gives 480; `walking` counts it by the picture. What one sees of
  swimming goes at the speed on land, so a bonus for swimming is not seen; `SwimmingSpeed` is for sums only.
- **Numbers of 7 digits,** as in the game. Where an outcome is cut or rounded to a whole number, the last digit can
  decide. Held against exact arithmetic that happens with 2 of 100 pockets, which then differ by one percent, with 1 of
  1,000 offers and repairs, and with less than 1 of 10,000 prices. `[own]` For pockets the game does the same in
  all of 2,340 cases. `[measured]`
- **Strange numbers do no harm.** A setting or a value that is 0, below 0, endless or no number gives a finite number
  all the same. The tests ask every rule 20,000 times with such numbers and such settings.
- **The persons of a game** come out: `person_files` in [tools/files](../tools/files) works out the 440 of the main file
  that go by a level of their own. 337 have all of their 31 numbers so, to the last one. The others have old numbers in
  the file: 15 of them differ in health only, and that one fits older settings. `[file]`

## Not here

- The tumblers of a lock by hand, and how somebody who fights chooses his moves: they are not in BEHAVIOUR.md.
- Magic. Where a rule needs a number of it, such as armour from a spell, it is handed in.
