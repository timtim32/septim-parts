# The rules of a person: what this part must do

From the page of the describing side of 27 December 2026, its chapters 1 to 6, with its answers of the same day. Magic is not part of this.

- `[file]`: seen in the game's own files.
- `[measured]`: the running game gave it. All **values of settings** on this page are `[measured]`: the game wrote its whole list.
- `[code]`: only read, not tried. **All formulas and all examples here are `[code]`**, but for those that say `[measured]` beside them. That is not repeated at each line.

**How to read it.** *Cut* means: throw away what stands behind the point (−2.7 becomes −2). *Down* and *up* mean to the next whole number below or above. *Held* at 0 to 100 means: below 0 it is 0, above 100 it is 100.
*Now* is the value with all that magic, scripts and wounds do to it; *base* is the value without. A name like `fJumpHeightMax` is a setting with its name in the game; a mod can change each of them, so read it, do not
build it in. The game counts with numbers of about 7 digits, so the last digit of an example may differ.

**Faults of the old game.** What counts in numbers, order or saves **stays**; what is only seen or heard is **repaired** (decided by the user on 27 December). They are marked **Fault**.

## In short

1. Speed comes from speed, the weight one *wears*, and athletics. For a creature there is one number; its running animation makes it faster.
2. Whoever carries more than 5 × strength stands still.
3. A jump is 64 to 164 high. A fall hurts only after 1.2 seconds, and the skill hardly helps.
4. A value has four layers: base, magic, scripts, wounds. Wounds are never above 0.
5. Luck moves every skill by −20 to +20 before it is used in a sum.
6. Tired people hit, block and resist blows half as well.
7. A blow goes in this order: sneak attack, resistance, armour, block, difficulty.

## 1. Walking

70 units are a metre. Speeds are units a second, not rounded.

### The weight one wears

`worn weight = weight of all worn things + (load − weight of all carried things)`, not below 0.

- Arrows do not count, worn or not. The second part is what magic does to the load: a spell that adds 20 to the load also adds 20 here.
- **Heavy armour** weighs `fPerkHeavyArmorExpertSpeedMult` 0.5 of its weight for an expert and `fPerkHeavyArmorMasterSpeedMult` 0 for a master. **Light armour** weighs `fPerkLightArmorExpertSpeedMult` 0 from expert on.
  Steps of a skill are told in part 3; here they go by the base skill.

### Walking speed of a person

`(1 − worn weight / 150 × hindrance) × (90 + 40 × speed / 100)`

- Worn weight is held at `fMoveWeightMax` 150; the least is `fMoveWeightMin` 0. Speed is the value now, a whole number, 0 and up, **not** held at 100.
- Hindrance is `fMoveEncumEffect` 0.4 with the weapon drawn, `fMoveEncumEffectNoWea` 0.3 without. Without a weapon in hand the result is times `fMoveNoWeaponMult` 1.1.
- 90 and 130 are `fMoveCharWalkMin` 90 and `fMoveCharWalkMax` 130.
- Sneaking: times `fMoveSneakMult` 0.6. Never below 0.

| speed | worn weight | weapon drawn | sneaks | **comes out** |
|---|---|---|---|---|
| 50 | 0 | no | no | **121** |
| 50 | 0 | yes | no | **110** |
| 50 | 60 | yes | no | **92.4** |
| 100 | 200 | yes | no | **78** |
| 40 | 20 | no | yes | **67.162** |

### Running

`walking speed × (3 + athletics / 100)`: `fMoveRunMult` 3, `fMoveRunAthleticsMult` 1. The walking speed is the one above, also with sneaking in it. Athletics is the value now, not held at 100.

| speed | worn weight | weapon drawn | sneaks | athletics | **comes out** |
|---|---|---|---|---|---|
| 50 | 0 | no | no | 0 | **363** |
| 50 | 0 | no | no | 50 | **423.5** |
| 50 | 60 | yes | no | 50 | **323.4** |
| 100 | 0 | no | no | 100 | **572** |
| 40 | 20 | no | yes | 30 | **221.633** |

### A creature

`(1 − worn weight / 150 × 0.4) × (5 + 295 × speed / 100)`: `fMoveCreatureWalkMin` 5, `fMoveCreatureWalkMax` 300, and `fMoveEncumEffect` always. Here the worn weight is not held at 150. Never below 0.

**A creature has one number**, for walking and running. Athletics plays no part. That it does run faster comes from its animations, see the next heading. A horse is a creature.

| speed | worn weight | **comes out** |
|---|---|---|
| 0 | 0 | **5** |
| 10 | 0 | **34.5** |
| 50 | 0 | **152.5** |
| 50 | 75 | **122** |

### Speed on the screen

The speed asked is reached by playing the animation faster or slower: `speed asked / own speed of the animation`.

- A **person**: the own speed is that of the animation *forward* (walking or running), also when he goes backwards or sideways. So sideways he goes at `speed asked × own speed of the sideways animation / own speed of the
  forward one`.
- A **creature**: the own speed is always that of the *walking* animation forward, also when it runs. So the running animation takes it on at `speed asked × own speed of running / own speed of walking`, which is faster.
- With a speed asked below 1 he stands still.
- So the room should hand `walking` the speed that comes out of this, not the number of the formula. The own speed of each animation stands in no list: the game works it out from the animation, as the way forward in one round / its time.
- A game controller pushed half way: the speed is times that share.

### Swimming

There are two answers. Both are right, each for its own use:

- **In sight** the game picks the swimming animations, and plays them at the rate for the **walking or running speed on land**, as told above. The next formula is not asked for it.
- **For sums** (how long a way takes, how long somebody can stay under water, the time that waiting costs) it is:
  - slowly: `walking speed without sneaking × (1 + swim bonus / 100) × (0.5 + 0.02 × athletics / 100)`: `fMoveSwimWalkBase` 0.5, `fMoveSwimWalkAthleticsMult` 0.02
  - fast: `running speed without sneaking × (1 + swim bonus / 100) × (0.5 + 0.1 × athletics / 100)`: `fMoveSwimRunBase` 0.5, `fMoveSwimRunAthleticsMult` 0.1

| speed | worn weight | weapon drawn | athletics | swim bonus | fast | **comes out** |
|---|---|---|---|---|---|---|
| 50 | 0 | no | 0 | 0 | no | **60.5** |
| 50 | 0 | no | 100 | 0 | no | **62.92** |
| 50 | 0 | no | 50 | 0 | yes | **232.925** |
| 50 | 0 | no | 50 | 50 | yes | **349.388** |

**What one sees** `[measured]`, twice, on 27 December, in deep water at City Isle; the speed was the same over the whole stretch:

| | athletics 0 | athletics 100 | athletics 0, swim bonus 100 |
|---|---|---|---|
| slowly | 107.9 | 107.9 | 107.9 |
| fast | 323 | 430 | 322 |

So athletics makes fast swimming 1.33 times as fast, exactly as on land, and slow swimming not at all. **A bonus for swimming changes nothing that one sees.** That is a fault in numbers, so it stays.

### Flying

`(5 + 295 × speed / 100) × (1 − 0.4 × worn weight)`, never below 0: `fMoveMinFlySpeed` 5, `fMoveMaxFlySpeed` 300. **Fault, stays:** the worn weight is not divided by 150 here, so with 2.5 it cannot move. Flying creatures
wear nothing, so nobody sees it. Like the formula for swimming, it is for sums and not for what is in sight.

| speed | worn weight | **comes out** |
|---|---|---|
| 0 | 0 | **5** |
| 50 | 0 | **152.5** |
| 50 | 1 | **91.5** |
| 50 | 2.5 | **0** |

### Following

Somebody who follows another person (not the player) goes **no faster than the one in front**. Within 150 units of him, he goes 50 slower than that. This only takes speed away: a slow follower does not get faster.
At exactly 150 the 50 is not taken off. When what is left is nothing or less, also because the one in front cannot move, he keeps his own speed, even when it is the higher one.

### Far away

People who are not near the player go at **walking speed** always, also when they would run. The farthest ones go `fLowActorSpeedBoost` 2 times as fast.

### How much one may carry

`5 × strength`: `fActorStrengthEncumbranceMult` 5, strength now, never below 0.

- **Too heavy** is: load, cut to a whole number, is **more** than this. Exactly equal is allowed.
- Too heavy means: every speed is 0 and there is no jump. A fighter other than the player makes no power blow then.
- The load of the player is all he carries. The things that belong to a quest weigh nothing.
- For all others the weight of their things counts at most up to what they may carry. So they are only too heavy when magic makes them so.

| load | strength | **too heavy** |
|---|---|---|
| 200 | 40 | **no** |
| 200.9 | 40 | **no** |
| 201 | 40 | **yes** |
| 1 | 0 | **yes** |

### Jumping

`height asked = 64 + 100 × acrobatics / 100`: `fJumpHeightMin` 64, `fJumpHeightMax` 164. Acrobatics is the value now, a whole number, not held at 100.

Speed at the start: `√(2 × gravity × height)`. (`walking` measured that a jump rises 0.965 of the height asked.)

| acrobatics | **height** |
|---|---|
| 0 | **64** |
| 5 | **69** |
| 50 | **114** |
| 100 | **164** |
| 150 | **214** |

- **Who may jump** (the player): not on a horse, not too heavy, not in the middle of a power blow or a dodge. During a normal blow only from apprentice on.
- **With the block held**, a journeyman dodges instead of jumping.
- **It costs** `fFatigueJumpBase` 30 fatigue (`fFatigueJumpMult` × share of the load comes on top; that is `fFatigueJumpMult` 0). An expert pays times `fPerkJumpFatigueExpertMult` 0.5.
- **Steering in the air:** in each step of 1/60 s the wanted direction takes over `0 + 0.3 × acrobatics / 100` of the speed: `fJumpMoveBase` 0, `fJumpMoveMult` 0.3. So with acrobatics 0 one cannot steer at all, and with 100 it goes by three tenths
  each step, which is nearly at once.
- One can still jump within 0.05 s after the ground is gone. A master of acrobatics (100, value now) can also jump from the surface of water.

### Falling

1. Time counts only while he falls at `fJumpFallVelocityMin` 600 or faster with nothing under him. From rest that begins after 1.165 s, about 350 units (5 m) down. The frame in which he lands counts at some heights and not at others `[measured]`: from 480, 500 and 700 it did, from 470 and 1000 it did not. That is 1.7 points at 60 frames a second, and nobody has to copy it.
2. Less than `fJumpFallTimeMin` 0.2 s of it does nothing. That is about 470 units (7 m) in all, at 60 frames a second.
3. Otherwise `damage = (80 × seconds + 0) × (1.25 − 0.01 × acrobatics / 100)`: `fJumpFallTimeMult` 80, `fJumpFallTimeBase` 0, `fJumpFallSkillBase` 1.25, `fJumpFallSkillMult` -0.01. Not rounded.

`walking` already hands over these seconds, so only step 3 is left to do.

| seconds at 600 or faster | acrobatics | **damage** |
|---|---|---|
| 0.19 | 0 | **0** |
| 0.2 | 0 | **20** |
| 0.5 | 0 | **50** |
| 0.5 | 100 | **49.6** |
| 1 | 50 | **99.6** |

**In the game** `[measured]`, on 27 December, from rest, 60 frames a second. Health is read as a whole number, cut off, so the damage can look up to 1 too large; the last four were done with `fJumpFallTimeMult` 800, to see more:

| Units | acrobatics | damage | the rule, without and with the frame of landing |
|---|---|---|---|
| 450, 460 | 0 | 0 | 0 |
| 470 | 0 | 20 | 20, 21.7 |
| 480 | 0 | 22 | 20, 21.7 |
| 500 | 0 | 25 | 23.3, 25 |
| 700 | 0 | 50 | 48.3, 50 |
| 700, ten times | 0 | 501 | 483.3, 500 |
| 700, ten times | 50 | 499 | 481.4, 498 |
| 700, ten times | 100 | 497 | 479.5, 496 |
| 1000, ten times | 100 | 811 | 810.1, 826.7 |

The falls of 470, 500 and 700 with acrobatics 0 were done twice, the others once.

**From a height**, on paper: from rest, with gravity 515 and acrobatics 0, without the frame of landing. In the game it can be 1.7 more at 60 frames a second:

| Units | metres | seconds that count | damage |
|---|---|---|---|
| 480 | 6.9 | 0.2 | 20.026 |
| 500 | 7.1 | 0.228 | 22.842 |
| 700 | 10 | 0.484 | 48.372 |
| 1207 | 17.2 | 1 | 99.999 |
| 2100 | 30 | 1.691 | 169.071 |

- **Fault, stays:** acrobatics is divided by 100 twice, so 100 points take off less than 1 % and not 80 %. `[measured]`: 100 points take off 0.8 %.
- **On a horse** the horse is hurt, with the *rider's* acrobatics. The rider gets times `fJumpFallRiderMult` 0. A horse at a gallop falls with nearly three times the gravity (measured by `walking`), so it is hurt from less height.
- **No damage** for creatures that fly, for who sits or lies, and in water.
- Nobody did this damage, so the difficulty does not change it. It does practise acrobatics (part 3).
- The time of a fall that goes on is kept in a save.

### Breath

`4 + 0.3 × endurance` seconds: `fActorSwimBreathBase` 4, `fActorSwimBreathMult` 0.3. It runs while the water stands over 0.875 of his height. Empty, it takes `fActorSwimBreathDamage` 0.2 of the base health a second. Fish, and whoever has a spell to breathe under
water, get it back. People other than the player swim up in time: when the breath left is less than the way up at swimming speed, plus one second.

| endurance | **comes out** |
|---|---|
| 0 | **4** |
| 40 | **16** |
| 100 | **34** |

## 2. The layers of a value

There are 8 attributes, 3 pools (health, magicka, fatigue), the load, 21 skills, and some 40 others (resistances, how invisible one is, how brave, …).

`now = base + magic + scripts + wounds`

| Layer | What goes in | How far |
|---|---|---|
| base | from the file, growing, levels | attributes and skills 0 to 255 in the file; growing stops at 100 |
| magic | effects that end, and worn things | any, also below 0 |
| scripts | what a script adds and takes | any |
| wounds | what blows, spells and effort take | **never above 0**: healing stops at the full value |

- Asked as a whole number, the **sum** is cut for the player. For everybody else it is cut twice: base + scripts + wounds first, then that whole number + magic. This can make a difference of 1.
- The now value can be below 0 and above 100. Each formula says if it holds it.
- Far away from the player only health, magicka and fatigue take wounds. The other values lose nothing there.
- For the **load**, what one carries takes the place of the base.
- Bounty, fame and infamy have no layers.
- In god mode the player's health, magicka and fatigue do not go down.

### The three pools

**The player**: the base is worked out from the attributes *now*, each time it is asked. So a ring of endurance gives health at once, and taking it off takes it away.

- **Health** `= 2 × endurance (cut) + stored part`: `fPCBaseHealthMult` 2. The stored part begins at 0 and grows with levels (part 3). Strength plays no part.
- **Magicka** `= 2 × intelligence (cut) × multiplier / 10`: 1 + `fPCBaseMagickaMult` 1. The multiplier is a value of its own, given by races and birth signs; when it is 0 it counts as 10.
- **Fatigue** `= strength + willpower + agility + endurance`.

| endurance | stored part | **comes out** |
|---|---|---|
| 40 | 0 | **80** |
| 50 | 0 | **100** |
| 53 | 21 | **127** |

| intelligence | multiplier value | **comes out** |
|---|---|---|
| 40 | 0 | **80** |
| 50 | 15 | **150** |
| 45 | 20 | **180** |

**The others**: the base is a stored number. For 2,008 of the 2,482 persons a flag says that it is worked out from their level (`ACBS`, 0x10) `[file]`; for the rest it stands in the file. When worked out:

**`n` = his level − 1** in all of this. Somebody of level 1 has `n` = 0. *Rounded* means here: to the nearest, and a half to the **even** number (6.5 becomes 6, 7.5 becomes 8).
`[file]`: the game's file holds the numbers that were worked out before. For the 440 persons with a level of their own, 337 have all of their 31 numbers exactly so; the others were not worked out again after a change of their class, and the game does that when it starts. Of these, 15 differ in health only, and that comes out with 0.5 and 3 instead of the 0.4 and 4 below: older settings.

- **Health**: `(strength + endurance) × 0.5, cut, + n × (4 + a + b)`; `a` is 1 when endurance is a main attribute of the class; `b` is +1 for a fighting class, −1 for a magic class, 0 for a stealth class.
  When `n` is below 4 the sum is times `0.4 + 0.6 × n / 4`. Then cut. (`fNPCAttributeHealthMult` 0.5, `iNPCBasePerLevelHealthMult` 4, `iLowLevelNPCMaxLevel` 4, `fLowLevelNPCBaseHealthMult` 0.4)
- **Magicka** `= intelligence × (1 + 1.5)`, cut: `fNPCBaseMagickaMult` 1.5. **Fatigue** as above.
- **Attributes** (all but personality): that of the race and sex, + `fAttributeClassPrimaryBonus` 5 and + `fAttributeClassSecondaryBonus` 5 for the two of the class, and for each skill under that attribute: + n when it is a main skill, + 0.2 × n when
  not. Held at 100, then rounded.
- **Skills**: a main skill is n + 25, another one 0.1 × n + 5. In the class's specialization + 5 + 0.5 × n more. Plus what the race gives. Held at 100, then rounded.

| strength | endurance | n (level − 1) | endurance is a main attribute | kind of class | **comes out** |
|---|---|---|---|---|---|
| 50 | 40 | 1 | no | magic | **26** |
| 50 | 40 | 3 | yes | combat | **53** |
| 50 | 50 | 4 | no | stealth | **66** |
| 75 | 80 | 20 | yes | combat | **197** |

### Getting it back

| | a second |
|---|---|
| Fatigue | `fFatigueReturnBase` 10 (+ `fFatigueReturnMult` 0 × endurance) |
| Magicka | `(0.75 + 0.02 × willpower) × most magicka / 100`: `fMagickaReturnBase` 0.75, `fMagickaReturnMult` 0.02. Nothing while casting, and nothing with the value "stunted" above 0 |
| Health | nothing by itself, see below |

| willpower | most magicka | **comes out** |
|---|---|---|
| 50 | 100 | **1.75** |
| 100 | 200 | **5.5** |
| 30 | 80 | **1.08** |

**Sleeping and waiting are the same here.** Each hour of it gives the player his full health, and 3600 seconds of magicka and fatigue, which is nearly always all of it. A fast journey gives the full health too when it takes a whole hour or more, but only
2 seconds of magicka and fatigue for each hour. Everybody near him is healed at the same time. Only a night's sleep gives a level. An hour of waiting is therefore the cheapest way to heal, and players know it.

**Running** costs 8 a second (`fFatigueRunBase` 8, + `fFatigueRunMult` 0 × share of the load) times a number for the step of athletics: `fPerkAthleticsNoviceFatigueMult` 1, `fPerkAthleticsApprenticeFatigueMult` 0.75, `fPerkAthleticsJourneymanFatigueMult` 0.5,
`fPerkAthleticsExpertFatigueMult` 0.25, `fPerkAthleticsMasterFatigueMult` 0. The 10 that come back go on meanwhile, so nobody gets tired from running alone: a novice still gains 2 a second.

| athletics (base) | **comes out** |
|---|---|
| 24 | **8** |
| 25 | **6** |
| 50 | **4** |
| 75 | **2** |
| 100 | **0** |

Effort never takes fatigue below 0; blows and spells can. Holding a drawn bow costs the player `fMarksmanFatigueBurnPerSecond` 15 a second while he is a novice.

### Being tired

`1 − 0.5 × (1 − fatigue now / base)`: `fFatigueBase` 1, `fFatigueMult` 0.5. It is called the **tired factor** below. It is not held: with more fatigue than the base it is above 1.

| fatigue now / most | **comes out** |
|---|---|
| 1 | **1** |
| 0.5 | **0.75** |
| 0 | **0.5** |
| 1.2 | **1.1** |

## 3. Skills and levels

### Steps

novice, apprentice from `iSkillApprenticeMin` 25, journeyman `iSkillJourneymanMin` 50, expert `iSkillExpertMin` 75, master `iSkillMasterMin` 100. They go by the **base** skill, so magic does not lift anybody a step. Where a sum below says otherwise, it is named.

### Luck

`skill used = skill now + 0.4 × luck now − 20, held 0 to 100`: `fActorLuckSkillMult` 0.4, `iActorLuckSkillBase` -20. With luck 50 it changes nothing. Below, "lucky" means that this was done.

| skill | luck | **comes out** |
|---|---|---|
| 50 | 50 | **50** |
| 50 | 100 | **70** |
| 50 | 0 | **30** |
| 95 | 80 | **100** |
| 5 | 30 | **0** |

### Practice

Every use of a skill adds a number from its record (`SKIL`, two numbers) `[file]`. Some uses multiply it. At base 100 or more nothing is added.

The skill rises by one when the sum is **more** than:

`(skill × 0.35) ^ 1.5 × 0.75 when it is of the own specialization × (0.75 main skill, 1.25 other)`

(`fSkillUseFactor` 0.35, `fSkillUseExp` 1.5, `fSkillUseSpecMult` 0.75, `fSkillUseMajorMult` 0.75, `fSkillUseMinorMult` 1.25). When this is 0 it is 1. What was too much is kept for the next step, but one use never gives more than one step.

| skill | own specialization | main skill | **uses needed** |
|---|---|---|---|
| 5 | no | no | **2.894** |
| 25 | yes | yes | **14.559** |
| 25 | no | no | **32.354** |
| 50 | yes | yes | **41.179** |
| 99 | no | no | **254.956** |

A book that teaches gives a step and leaves the practice as it is. A trainer too:

- price `= skill now × 10, cut`: `fTrainingCostMult` 10;
- at most `iTrainingSkills` 5 steps for each level of the player;
- not when the skill now is as high as the trainer teaches.

| skill now | **comes out** |
|---|---|
| 5 | **50** |
| 44 | **440** |
| 69 | **690** |

### Levels

- After `iLevelUpSkillCount` 10 steps in main skills the player may rise a level, when he sleeps. More than ten are kept for the next one.
- **Every** step, also of other skills, counts for the attribute of that skill. The counts are kept in blocks: with each tenth main step the block is closed (that step still belongs to it) and a new one begins. A new level uses the
  **oldest** block. So who waits with sleeping loses nothing.
- He chooses three attributes. Each gets +1, or more when steps counted for it: 1–4: +2, 5–7: +3, 8–9: +4, 10 and more: +5 (`iLevelUp01Mult` to `iLevelUp10Mult`: 2 2 2 2 3 3 3 4 4 5). Held at 100.
- **Health**: the stored part gets + 0.1 × base endurance, the whole cut (`fStatsHealthLevelMult` 0.1). Endurance is that **after** the rise. Later endurance does not make up for earlier levels.
- The trainer counts from 0 again. Persons whose numbers go by the player's level are worked out again.
- **Fault, stays:** the counts of the three specializations, which the levels take off again, are gone through as if there were four. So they are taken off unevenly. Nothing that a player notices was found to use them; they are kept in a save, as three bytes: fighting, magic, stealth. How they go:
  - All three are 0 when the race or the class is chosen. Each rise of a skill, main or not, adds 1 to that of its specialization.
  - At a new level, `iLevelUpSkillCount` 10 times: the next in the row *fighting, magic, stealth, nobody*, and again from the front; it loses 1 when it is above 0. With 10 that is up to 3 off fighting, up to 3 off magic, up to 2 off stealth, and 2 turns are lost.

| rises that count for it | **more for the attribute** |
|---|---|
| 0 | **1** |
| 4 | **2** |
| 5 | **3** |
| 8 | **4** |
| 10 | **5** |
| 14 | **5** |

## 4. Prices

*M* is the lucky mercantile of the **trader**, cut. *D* is how much he likes the player, 0 to 100. The player's own mercantile does **not** change the price itself, only how far he can haggle.

**Buying from him**: `share = 300 − 9.9 × √(200 − M) − 1.5 × cut((D − 50) / 10)`, in percent. `price = (share − haggle) × value`, up. Never less than the value.

**Selling to him**: `share = 5 × √(200 − M) − 20 + 1.5 × cut((D − 50) / 10)`. `price = (share + haggle) × value`, up. Never more than the value, and never more than his gold. While the player is a novice, it is also times the condition of the thing.

(`fBarterBuyBase` 300, `fBarterBuyMult` 9.9, `fBarterSellMult` 5, `fBarterSellBase` -20, `fBarterDispBase` 1.5)

- A master of mercantile buys and sells everything at its value, and the trader has `iPerkExtraBarterGoldMaster` 500 gold more.
- **Fault, stays (to be measured):** when selling, *D* is how much the trader likes **himself**. So being liked does not help when selling.

| value | mercantile of the trader | liking | haggle % | **comes out** |
|---|---|---|---|---|
| 100 | 50 | 50 | 0 | **179** |
| 100 | 50 | 50 | 20 | **159** |
| 100 | 80 | 75 | 0 | **189** |
| 15 | 30 | 32 | 0 | **26** |
| 100 | 0 | 100 | 40 | **113** |

| value | mercantile of the trader | liking | haggle % | condition % | **comes out** |
|---|---|---|---|---|---|
| 100 | 50 | 50 | 0 | 100 | **42** |
| 100 | 50 | 50 | 20 | 100 | **62** |
| 100 | 80 | 75 | 0 | 100 | **38** |
| 100 | 50 | 50 | 0 | 60 | **25** |
| 15 | 30 | 32 | 0 | 100 | **7** |

**Haggling.** One slider from 0 to `fBarterHaggleMax` 40 %, for buying and selling. The trader takes the offer when it is 0, or when

`((player's lucky mercantile − his + 100) / 10) ^ 1 − 0.55 × haggle + 0.5 × cut((D − 10) / 10)` is 0 or more.

(`fBarterHaggleCurve` 1, `fBarterHaggleBase` 0.55, `fBarterHaggleDispMult` 0.5; both skills cut.) No chance is in it: the same offer always gets the same answer. When he refuses he likes the player 1 less (`iBarterDispositionPenalty` -1);
a deal makes him like the player more by 0.01 × the price (`fBarterDispositionMod` 0.01).

| mercantile of the player | of the trader | liking | haggle % | **taken** |
|---|---|---|---|---|
| 20 | 50 | 50 | 16 | **yes** |
| 20 | 50 | 50 | 17 | **no** |
| 100 | 50 | 50 | 30 | **yes** |
| 5 | 95 | 90 | 9 | **yes** |
| 50 | 50 | 50 | 0 | **yes** |

**Fault, stays:** haggling was meant to teach more when selling at a better price. The haggle is made a share as a whole number, so it is always 0, and 0 counts as "nothing special".

**The value of a thing** with magic in it:

| | |
|---|---|
| charged | value + 0.4 × charge + 0.4 × cost of the enchantment (`fEnchantmentPointsMult` 0.4, `fEnchantmentEffectPointsMult` 0.4) |
| always on | value + for each effect: its trade number × its strength (5 when it has none) |
| a scroll | value + `fScrollCostMult` 0.5 × cost of the spell |
| a spell | its cost |

A thing with value 0 stays 0.

**Repairing by a smith**: `(share of the condition that is lost) × value × 0.9`, cut (`fRepairCostMult` 0.9). **Charging**: `charge that is lost × 1`, cut (`fRechargeGoldMult` 1).

**Repairing oneself**: a hammer gives `armorer × 1 + strength × 0.1` condition, cut (`fRepairArmorerMult` 1, `fRepairStrengthMult` 0.1). Up to the full condition, an expert to 1.25 of it. The hammer breaks with a chance of `30 − 0.2 × lucky armorer` %
(`fRepairSkillBreakBase` 30, `fRepairSkillBreakMult` -0.2), half of that from apprentice (`fRepairBreakApprenticeMult` 0.5), never for a master. An apprentice or lower cannot repair things with magic in them.

## 5. Locks, pockets, liking and being seen

### Locks

The number of a lock says how many of the five tumblers have to be set:

| Lock | 0–`iLockLevelMaxVeryEasy` 7 | –`iLockLevelMaxEasy` 20 | –`iLockLevelMaxAverage` 40 | –`iLockLevelMaxHard` 80 | more |
|---|---|---|---|---|---|
| Tumblers | 1 | 2 | 3 | 4 | 5 |

More than `iLockLevelMaxVeryHard` 99 needs its key.

**The button that tries by itself**: `chance % = ((45 + security × 0.3) / 100) ^ tumblers still open × 100 − 4`: `fLockPickAutoBase` 45, `fLockPickAutoDifficulty` 0.3, `fLockPickAutoOffset` -4; security now, held at 100. It opens when a number from 0.00 to 99.99
is below it. When it fails, the pick breaks. Within one kind the number of the lock does not matter.

| security | tumblers open | **chance %** |
|---|---|---|
| 0 | 1 | **41** |
| 50 | 1 | **56** |
| 50 | 3 | **17.6** |
| 50 | 5 | **3.776** |
| 100 | 5 | **19.73** |

The game with the tumblers by hand has speeds of its own, which hang on security by tens. They are not on this page.

### Pockets

`chance % = 40 + 0.6 × thief's lucky sneak − 0.6 × victim's lucky sneak − 0.1 × value of what is taken`, cut, held 5 to 85.

(`fPickPocketActorSkillBase` 40, `fPickPocketActorSkillMult` 0.6, `fPickPocketTargetSkillMult` -0.6, `fPickPocketTargetSkillBase` 0, `fPickPocketAmountMult` -0.1, `fPickPocketAmountBase` 0, `fPickPocketMinChance` 5, `fPickPocketMaxChance` 85.) It goes well when a whole number from 0 to 99 is below it.

The game counts with 7 digits at every step, in this order: thief, victim, value. So a sum that is just a whole number may come out 1 lower: thief 0, victim 2, value 168 gives 21, not 22. `[measured]`: 2,340 cases, all so; 59 of them are 1 lower than with exact numbers.

| sneak of the thief | of the victim | value | **chance %** |
|---|---|---|---|
| 20 | 10 | 10 | **45** |
| 50 | 10 | 100 | **54** |
| 100 | 5 | 1 | **85** |
| 10 | 60 | 200 | **5** |

### How much somebody likes somebody

The sum of these, each cut on its own except infamy; then the whole is cut and held 0 to 100:

| Part | |
|---|---|
| personality | `(1.5 × own + 0.5 × the other's) / 2`: `fDispActorPerMult` 1.5, `fDispActorPerBase` 0, `fDispTargetPerMult` 0.5, `fDispTargetPerBase` 0 |
| fame | `fDispTargetFameMult` 0.3 × fame of the other, held at ± `iDispFameMax` 20 |
| infamy | `(0.02 × own responsibility − 0.3) × (−0.3 × infamy)`, held at ± `fDispInfamyMax` 20: `fDispActorInfamyMult` 0.02, `fDispTargetInfamyMult` -0.3 |
| bounty | `(0.02 × own responsibility − 1) × (−0.003 × bounty)`, held at ± `iDispBountyMax` 20: `fDispActorBountyMult` 0.02, `fDispActorBountyBase` -1, `fDispTargetBountyMult` -0.003 |
| race | what his race thinks of the other's (`RACE`), × `fDispTargetRaceMult` 1 |
| groups | what his groups think of the other's (`FACT`) × `(1 + rank of the other in it)`; rank −1 when he is in none: `fDispTargetFactionRankBase` 1, `fDispTargetFactionMult` 1 |
| weapon drawn | `fDispTargetWeaponBase` -10 |
| illness | `fDispTargetDiseaseBase` -10; the game never says that somebody is ill, so it never counts |
| his own part for this one person | from talking, bribes, crimes, scripts |

Fame, infamy and bounty do not count for creatures.

- **Fault, stays:** in infamy, the −0.3 in the first part should have been `fDispActorInfamyBase` -1. So people with a responsibility above 15 dislike infamy, not only those above 50.
- **Fault, stays:** the rank is multiplied by `fDispTargetFactionMult` where `fDispTargetFactionRankMult` 0.5 was meant, so a rank counts twice as much.

| own personality | other personality | responsibility | fame | infamy | bounty | race | faction | rank in it | weapon drawn | own part | **comes out** |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 40 | 40 | 50 | 0 | 0 | 0 | 0 | 0 | -1 | no | 0 | **40** |
| 40 | 40 | 50 | 30 | 0 | 0 | 5 | 20 | 1 | no | 0 | **94** |
| 40 | 40 | 80 | 0 | 40 | 0 | 0 | 0 | -1 | no | 0 | **24** |
| 40 | 40 | 80 | 0 | 0 | 1000 | 0 | 0 | -1 | yes | 0 | **29** |
| 60 | 100 | 20 | 100 | 0 | 0 | -10 | 0 | -1 | no | 5 | **85** |

**Talking somebody round.** The most that one round can give: `(1 − D / 100) ^ 1.3 × (own speechcraft − his + 100) × 0.3`, cut, at most 100 − D: `fPersuasionCurve` 1.3, `fPersuasionMod` 0.3; a D of 0 counts as 1. Which of the four ways he loves, likes, dislikes and
hates is fixed for each person: it follows from his number, so it is the same in every game. The four count `fPersuasionReactionLove` 100, `fPersuasionReactionLike` 50, `fPersuasionReactionDislike` -50 and `fPersuasionReactionHate` -150 % (an expert has
`fPersuasionReactionHatePerk` -100 for the last).

| liking | own speechcraft | his speechcraft | **comes out** |
|---|---|---|---|
| 50 | 40 | 40 | **12** |
| 50 | 80 | 20 | **19** |
| 90 | 100 | 10 | **2** |
| 0 | 5 | 50 | **16** |

**A bribe** costs `(0.1 × his level + own level − 0.03 × (own speechcraft − his − 100)) ^ 1.5`, times `fBribeScale` 1, cut, at most `iBribeAmountMax` 10000; for a master half of that, cut again. It gives `(100 − D) ^ 0.75 − responsibility / 10 + (own speechcraft − his) / 10`, cut, not below 0.
(`fBribeNPCLevelMult` 0.1, `fBribeSpeechcraftMult` 0.03, `fBribeCostCurve` 1.5, `fBribeCurve` 0.75)

| own level | his level | own speechcraft | his | **comes out** |
|---|---|---|---|---|
| 1 | 1 | 5 | 20 | **9** |
| 10 | 5 | 50 | 30 | **46** |
| 30 | 20 | 100 | 40 | **191** |

| liking | responsibility | own speechcraft | his | **comes out** |
|---|---|---|---|---|
| 50 | 50 | 40 | 40 | **13** |
| 90 | 80 | 20 | 60 | **0** |
| 20 | 10 | 100 | 10 | **34** |

**A crime that is seen** costs gold and liking. A witness raises the alarm when he likes the doer less than `fCrimeAlarmRespMult` 2 × his own responsibility.

| | gold | liking of the victim |
|---|---|---|
| Taking a thing | `fCrimeGoldSteal` 0.5 × value (value 0 counts as 1) | `fCrimeDispSteal` -0.5 × value |
| Picking a pocket | `iCrimeGoldPickpocket` 25 | `fCrimeDispPickpocket` -25 |
| Being where one may not be | `iCrimeGoldTresspass` 5 | `fCrimeDispTresspass` -20 |
| Attack | `iCrimeGoldAttack` 40 | `fCrimeDispAttack` -10 |
| A horse | `iCrimeGoldStealHorse` 250 | `fCrimeDispSteal` -0.5 × `iCrimeGoldStealHorse` 250 |
| Murder | `iCrimeGoldMurder` 1000 | `fCrimeDispMurder` -50 |

Another witness loses his responsibility / 100 of it. When the crime is paid off, everybody who knew of it, guards not counted, gets that back, the victim twice that share. So with a responsibility below 50 the victim keeps a grudge, and above 50 he likes the doer more than before (**fault, stays**).

**Starting a fight.** With aggression 0, never. Otherwise he starts when this is above 0: `(aggression − 55) + (50 − liking) + (1 − 0.005 × distance, at most 0)`, and when the other is already fighting somebody whom he likes better: `+ (liking of that one − 25)`.
Cut, at most 100. (`fFightAggrBase` -55, `fFightAggrMult` 1, `fFightDispBase` 50, `fFightDispMult` -1, `fFightDistanceBase` 1, `fFightDistanceMult` -0.005, `fFightFriendDispBase` -25, `fFightFriendDispMult` 1) How a fighter chooses his moves belongs to the page about minds.

### Being seen

The watcher looks at somebody. The outcome is a whole number; **more than 0 is seen**.

- `d = (reach − distance) / reach`; reach is `fSneakMaxDistance` 1500, outside `fSneakExteriorDistanceMult` 2 times that. Beyond it the outcome is 0, unless he attacks.
- **Sound** `= (steps × 1.3 when running + 25 when fighting) × d × 1.6`; steps are `14 + weight of the boots` when he moves, else 0. (`fSneakBootWeightBase` 14, `fSneakBootWeightMult` 1, `fSneakRunningMult` 1.3, `fSneakTargetInCombatBonus` 25, `fSneakSoundsMult` 1.6; without a free line of sight also
  × `fSneakSoundLosMult` 1, so walls do not dampen.)
- **Light** `= (light on him − 5) × d × (100 − blindness of the watcher) / 100 × (100 − chameleon) / 100 × 1.4`; 0 without a free line of sight. Never below 0. (`fDetectionSneakLightMod` -5, `fSneakLightMult` 1.4) Light goes from 0 to 100; with night eye the
  watcher has it times `fDetectionNightEyeBonus` 3, at most 100.
- **Skill** `= (d × lucky sneak of the watcher − lucky sneak of the other, only when he sneaks) × 0.5`: `fSneakSkillMult` 0.5. Both cut.
- `outcome = −25 + sound + light + skill + 100 when he attacks`: `fSneakBaseValue` -25, `fSneakTargetAttackBonus` 100. Between 0 and 1 it is 1; else cut.

Special cases:

- A watcher who **sleeps**: light is `fSneakSleepBonus` -10 instead.
- A sneaking **journeyman**: his boots weigh nothing. A sneaking **expert**: moving and running make no sound.
- **Invisible**, or chameleon 100 and more: the outcome **is** −100. Nothing else is worked out, so also an attack is not seen.
- **From beyond the reach**: 0, not seen. But when he attacks, the sum is made, with a `d` **below 0**: sound and light are then 0, the 100 stays, and the skill of the watcher counts against him. At twice the reach `d` is −1.
- At the very end, also for these: within 900 units the outcome gets more when the other has just **stolen** something: `fObjectWeightPickupDetectionMult` 1 × the weight of the thing, for `fDetectionActionTimer` 1.2 s. Then it is cut. So a heavy theft can give away an invisible thief only with a weight that makes up for the 100.
- When the two are fighting each other, his sneaking does not count.
- **Fault, stays:** in deep water there is no sound and only `fSneakSwimmingLightMult` 0.5 of the light, but the game looks where the **watcher** is, not the one who hides. So diving does not help, and a watcher under water is nearly blind.

| sneak of the watcher | of the target | distance | light | boots | sees him | moves | sneaks | runs | outside | **seen** |
|---|---|---|---|---|---|---|---|---|---|---|
| 20 | 20 | 500 | 50 | 9 | yes | yes | no | no | no | **48** |
| 20 | 50 | 500 | 50 | 9 | yes | yes | yes | no | no | **23** |
| 20 | 50 | 500 | 50 | 9 | no | yes | yes | no | no | **-18** |
| 60 | 50 | 1000 | 20 | 0 | yes | no | yes | no | yes | **-16** |
| 20 | 20 | 1600 | 90 | 9 | yes | yes | no | yes | no | **0** |

## 6. Blows

### What a weapon does

`damage of the weapon × 0.5 × (0.5 + 0.5 × condition) × (0.2 + 1.5 × lucky skill / 100) × (0.75 + 0.5 × strength / 100) × tired factor × power`

(`fDamageWeaponMult` 0.5, `fDamageWeaponConditionBase` 0.5, `fDamageWeaponConditionMult` 0.5, `fDamageSkillBase` 0.2, `fDamageSkillMult` 1.5, `fDamageStrengthBase` 0.75, `fDamageStrengthMult` 0.5.)

- Damage, skill, luck and strength are whole numbers; strength is held at 100. Condition is 0 to 1, an expert's repair gives up to 1.25. The outcome is not rounded.
- **Bow and arrow**: agility in the place of strength. Bow and arrow are worked out each on their own and added, then times how far the bow was drawn (0 to 1). The arrow has condition 1.
- The number in the player's inventory leaves the tired factor out.
- What magic adds to blows is added after this.

| damage in the file | skill | luck | strength | fatigue share | condition | power | **comes out** |
|---|---|---|---|---|---|---|---|
| 10 | 50 | 50 | 50 | 1 | 1 | 1 | **4.75** |
| 24 | 100 | 50 | 100 | 1 | 1 | 1 | **25.5** |
| 10 | 5 | 40 | 40 | 0.5 | 1 | 1 | **0.766** |
| 10 | 50 | 50 | 50 | 1 | 0.5 | 2.5 | **8.906** |

**Power**: 1 for a normal blow. A power blow is `fDamagePowerAttackBonus` 2.5 for a novice. From apprentice, standing `fDamagePowerAttackStandBonus` 3; sideways from journeyman `fDamagePowerAttackSideBonus` 2.5; back from expert `fDamagePowerAttackBackBonus` 2.5; forward for a master `fDamagePowerAttackForwardBonus` 2.5. These steps go by
the skill **now**. While sneaking a power blow has no power. With bare hands both health and fatigue are times the power; the fatigue is worked out from the health **without** it.

### Bare hands

`x = 0.75 × strength / 100 × lucky skill / 100 × tired factor`, at most 1. **Health** `1 + 14 × x`; **fatigue** `1 + 0.5 × health`, but 0 when the other lies stunned. Power counts for both.

(`fHandDamageStrengthBase` 0, `fHandDamageStrengthMult` 0.75, `fHandDamageSkillBase` 0, `fHandDamageSkillMult` 1, `fHandHealthMin` 1, `fHandHealthMax` 15, `fHandFatigueDamageBase` 1, `fHandFatigueDamageMult` 0.5)

| skill | luck | strength | fatigue share | **health, fatigue** |
|---|---|---|---|---|
| 5 | 50 | 40 | 1 | **1.21, 1.605** |
| 50 | 50 | 50 | 1 | **3.625, 2.812** |
| 100 | 50 | 100 | 1 | **11.5, 6.75** |
| 100 | 50 | 100 | 0.5 | **8.875, 5.438** |

A **creature** without a weapon does its own damage (`CREA`) × tired factor, cut.

### Armour

For each worn piece: `number in the file / 100, cut, × (0.35 + 0.65 × lucky skill / 100)`, down, at least 1; `× condition`, up. (`fArmorRatingBase` 0.35, `fArmorRatingMax` 1, `fArmorRatingConditionBase` 0, `fArmorRatingConditionMult` 1)

The pieces are added; then what magic gives is added; at most `fMaxArmorRating` 85. A **master of light armour** has `fPerkLightArmorMasterRatingMult` 1.5 times the sum of the **pieces**, not of what magic gives, when he wears no heavy piece and his light pieces cover `iPerkLightArmorMasterMinSum` 5 or more **of 100**. How much a piece covers is its number in *which piece wears*, below; the least is 10, so one light piece is enough. `[measured]`: leather boots alone (2) become 3, still 3 with the setting at 10, and stay 2 at 11; with magic of −10 it is −7; with an iron helmet on top there is no 1.5. A creature has only what magic gives it.

| number in the file | skill | luck | condition | **comes out** |
|---|---|---|---|---|
| 1000 | 5 | 50 | 1 | **3** |
| 1000 | 50 | 50 | 1 | **6** |
| 825 | 50 | 50 | 0.5 | **3** |
| 1875 | 100 | 50 | 1 | **18** |

### Block

`(0 + lucky block / 100) × tired factor × (1 with a shield, 0.5 with a weapon, 0.25 with bare hands)`, at most 0.75. Only against what comes from the front. Bare hands stop only bare hands. (`fBlockSkillBase` 0, `fBlockSkillMult` 1, `fBlockAmountWeaponMult` 0.5, `fBlockAmountHandToHandMult` 0.25, `fBlockMax` 0.75)

A novice pays `fFatigueBlockSkillBase` 20 + share blocked in fatigue for each block; others nothing (`fFatigueBlockSkillMult` 0, `fFatigueBlockBase` 0, `fFatigueBlockMult` 1).

| block | luck | fatigue share | with | **comes out** |
|---|---|---|---|---|
| 20 | 50 | 1 | shield | **0.2** |
| 50 | 50 | 1 | weapon | **0.25** |
| 90 | 50 | 1 | shield | **0.75** |
| 50 | 50 | 0.5 | hand | **0.094** |

### The order

1. **Resistance to normal weapons** of 100 or more: nothing happens. Weapons with magic in them, and those with a flag for it, pass. Bare hands pass from journeyman.
2. **Sneak attack**: when the attacker sneaks and is not seen (creatures cannot do this). One-handed weapons and bare hands × `fPerkSneakAttackMeleeNoviceMult` 4 for a novice, × `fPerkSneakAttackMeleeApprenticeMult` 6 from apprentice; bows × `fPerkSneakAttackMarksmanNoviceMult` 2 and × `fPerkSneakAttackMarksmanApprenticeMult` 3; two-handed weapons and
   staffs × 1. A master's sneak attack passes armour and block.
3. × (1 − resistance to normal weapons / 100). **This number is kept: it decides about staggering and pushing.**
4. The weapon wears by `fDamageToWeaponPercentage` 0.06 × its damage in the file, whatever it hits.
5. **Reflected**: that share goes to the attacker's health and is taken off here. Not for arrows.
6. **Armour**: × (1 − armour / 100). The armour wears by `damage before this step × armour / 100 × 9` (`fDamageToArmorPercentage` 9); not from bare hands.
7. **Block**: × (1 − share). What the block took off wears the shield or the weapon, for novice and apprentice.
8. **Difficulty**, then off the health. The fatigue of bare hands is times the share that got through steps 5 to 7.

| damage | armour | share blocked | **comes out** |
|---|---|---|---|
| 10 | 0 | 0 | **10** |
| 10 | 40 | 0 | **6** |
| 10 | 40 | 0.5 | **3** |
| 30 | 85 | 0 | **4.5** |

**Difficulty.** A slider *s* from −1 to 1. `f = 1 + 5 × s`; below 0 it is `1 / (1 + 5 × |s|)` (`fDifficultyDamageMultiplier` 5). Damage to the player is times *f*; damage from the player to others is divided by *f*. Only when somebody did it. Healing goes the other way
round. Blows between others stay as they are.

| slider | **comes out** |
|---|---|
| 0 | **1** |
| 0.5 | **3.5** |
| 1 | **6** |
| -0.5 | **0.286** |
| -1 | **0.167** |

**Which piece wears.** One piece, by chance of 100: head `iArmorDamageHelmChance` 10, chest `iArmorDamageCuirassChance` 25, legs `iArmorDamageGreavesChance` 15, hands `iArmorDamageGauntletsChance` 10, feet `iArmorDamageBootsChance` 10, shield `iArmorDamageShieldChance` 30. When nothing is worn there, it goes on to the next in this row, and after seven
tries nothing wears. That piece practises its skill. A novice's armour wears `fPerkLightArmorNoviceDamageMult` 1.5 times as fast, from journeyman `fPerkLightArmorJourneymanDamageMult` 0.5 times. For heavy armour by the skill in that: `fPerkHeavyArmorNoviceDamageMult` 1.5 and `fPerkHeavyArmorJourneymanDamageMult` 0.5. Below 1 it is broken.

- **Fault, stays:** after a block, the wear of the armour is times the share that was *blocked*, not the share that got through. So the better the block, the more the armour wears.
- **Fault, stays:** when the shield is the piece, it wears only when the **attacker** is blocking and is below journeyman. That is nearly never. (It still wears by step 7.)

### Staggering and pushing

**Stagger**: `chance = 0.3 × damage of step 3 (cut) / (lucky agility × tired factor)`, at most 0.3. He staggers when a number 0.00 to 0.99 (whole hundredths) is **not above** it. So with chance 0 it is still 1 in 100. When bare hands take his fatigue
to 0, always. (`fKnockdownDamageMult` 0.3, `fKnockdownDamageBase` 0, `fKnockdownAgilMult` 1, `fKnockdownAgilBase` 0, `fKnockdownChance` 0.3)

| damage before armour | agility | luck | fatigue share | **chance** |
|---|---|---|---|---|
| 10 | 50 | 50 | 1 | **0.06** |
| 30 | 30 | 50 | 1 | **0.3** |
| 0 | 50 | 50 | 1 | **0** |
| 20 | 100 | 50 | 0.5 | **0.08** |

From expert on, an arrow or a power blow backwards throws the other down in `iPerkMarksmanKnockdownChance` 5 of 100. For a master, an arrow or a power blow forwards makes him stiff in `iPerkMarksmanParalyzeChance` 5 of 100. These steps go by the **base** skill. There is **one** number of 0 to 99 for both, and stiff goes before thrown down: with 5 and 5 a master's arrow makes stiff and never throws.

**Push**, when he did not stagger and did not block: `(50 + 10 × damage of step 3 (cut)) × (1 − 0.008 × lucky agility / tired factor)`, at most `fKnockbackForceMax` 512; units a second, away from the attacker, for `fKnockbackTime` 1 s. (`fKnockbackDamageBase` 50, `fKnockbackDamageMult` 10, `fKnockbackAgilBase` 1, `fKnockbackAgilMult` -0.008)

**Fault, stays:** the tired factor divides here where it multiplies everywhere else. So a tired person is pushed **less** far.

| damage before armour | agility | luck | fatigue share | **comes out** |
|---|---|---|---|---|
| 10 | 50 | 50 | 1 | **90** |
| 30 | 30 | 50 | 1 | **266** |
| 100 | 50 | 50 | 1 | **512** |
| 10 | 50 | 50 | 0.5 | **70** |

### Reach, effort, arrows

**Reach** `= 128 × reach of the weapon` (`fCombatDistance` 128), bare hands `fHandReachMult` 0.6; times the size of the attacker.

**Effort of a blow** `= 7 + 0.1 × weight`, a power blow 5 times that (`fFatigueAttackWeaponBase` 7, `fFatigueAttackWeaponMult` 0.1, `fPowerAttackFatiguePenalty` 5). A creature's power blow costs what a normal one does. Not for bow and staff. A shot costs `fMarksmanFatigueBurnPerShot` 5.

| weight | power blow | **comes out** |
|---|---|---|
| 0 | no | **7** |
| 20 | no | **9** |
| 48 | no | **11.8** |
| 20 | yes | **45** |

**Speed of an arrow** `= 1500 × speed in the file × (draw + (1 − draw) × 0.01)`, draw from 0 to 1 (`fArrowSpeedMult` 1500, `fArrowWeakSpeed` 0.01).

| speed in the file | draw | **comes out** |
|---|---|---|
| 1 | 1 | **1500** |
| 1 | 0.5 | **757.5** |
| 1 | 0 | **15** |

**How it falls**, as a share of the gravity: `(0.3 − 0.002 × lucky marksman) × draw + 1.75 × (1 − draw)`, not below 0 (`fArrowGravityBase` 0.3, `fArrowGravityMult` 0.002, `fArrowWeakGravity` 1.75).

| marksman | luck | draw | **comes out** |
|---|---|---|---|
| 5 | 50 | 1 | **0.29** |
| 50 | 50 | 1 | **0.2** |
| 100 | 50 | 1 | **0.1** |
| 50 | 50 | 0.5 | **0.975** |
