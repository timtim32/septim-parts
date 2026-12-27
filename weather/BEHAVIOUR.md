# The clock and the weather: what this part must do

The page of the describing side of 27 December 2026, with its answers of the same day. The part [sky](../sky) draws; this page says what to hand it.

- `[file]`: seen in the game's own files, or in 303 different saves of our own test runs.
- `[measured]`: the running game gave it. The values of settings come from there.
- `[code]`: only read, not tried. **Where a line or a table has no mark, it is `[code]`**, but for the box here.

**Measured on 27 December `[measured]`, once, in Tamriel.** The game wrote the numbers it hands to the sky, and they were compared with the rules of this page, worked out from the game's files. 6,778 of 6,780 numbers agree:

- **Clear weather, 158 times of a day** (each hour, and dawn and dusk in steps of 5 minutes): the ten colours, both distances of the fog, the place of the sun, the direction of its light, how much sun and stars are seen, the wind. So **dawn and dusk are right**.
- **From clear to rain and back**, 27 times on each way: share of the change, fog, wind, drops.
- **Both moons** on six days: angle, how much they are seen, phase; and the fault after a jump of two days.

The two that differ: how much the sun is seen, at 5.75 and 20.25 to the last digit. There the game says 1 where the page says 0. It is one single picture, and only if the clock stands on exactly that number. Do not copy it.

Not measured: other weathers, other worlds, rooms, thunder, and how a weather is drawn.

**Faults of the old game.** What counts in numbers, order or saves **stays**; what is only seen or heard is **repaired** (decided by the user). They are marked **Fault** and listed in part 8.

This page is about what the game itself decides. It is the same for the old look and for the prettier one (rain with clouds and hills). The prettier one takes these numbers and does more with them.

Hours are written as numbers: 18.5 is half past six in the evening. A **share** goes from 0 to 1. A **byte share** is a byte of the file divided by 255.

## In short

1. The clock is six global values. A script may write each of them at any moment, and the clock goes on from there.
2. Usual speed: 30. One day of the game is 48 minutes of play.
3. Three can say which weather it is: a script that forces one, the region he is in, the climate of the world. The first of these that has one wins.
4. A new weather is drawn after some hours. In Cyrodiil that is **23 hours of the game**, 46 minutes of play.
5. Going from one weather to the next takes at most **0.99 hours of the game**, about 2 minutes of play. Nearly everything goes along evenly. Rain only begins in the last fifth.
6. A weather holds each colour four times: sunrise, day, sunset, night. The climate says at which hours these are.
7. The save keeps the hour, the weathers and how far the change is. Not which weather the other regions had.
8. Lamps, people and shops have no rule of their own in the clock. They ask it for the hour or the rain.

## 1. The clock

### Where it is kept

| Number | What | In the main file `[file]` |
|---|---|---|
| `35` | year | 433 |
| `36` | month, **counted from 0** | 7 |
| `37` | day of the month, counted from 1 | 27 |
| `38` | hour, with its fraction, 0 to 24 | 1 |
| `39` | days passed | 1 |
| `3A` | speed (`TimeScale`) | 30 |

- They are ordinary `GLOB` records. A mod or a script changes them like any other.
- If one is missing: year 427, month 7, day 17, hour 12, days passed 1, speed 30. No file of the game needs this `[file]`.
- In all 303 saves the hour of the global value and the hour kept with the sky were the same, and the day in the head of the save was days passed + hour / 24 `[file]`.

### How it goes

    hour = hour + speed x seconds of play / 3600

| When | Then |
|---|---|
| hour is **more than** 24 | hour − 24, day + 1, days passed + 1 |
| day is more than the length of the month | day − that length, month + 1 |
| month reaches 12 | month 0, year + 1 |

- At exactly 24 nothing happens yet; the next step does it.
- At most one month in one step.
- Lengths of the months, 0 to 11: 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31. No leap years.
- **Day of the week** = days passed, without its fraction, mod 7. 0 is the first.
- **Season**: months 11, 0, 1 winter; 2 to 4 spring; 5 to 7 summer; 8 to 10 autumn.
- A script that writes the hour changes only the hour. It does not touch the day, also not when it goes back.

**Keep a finer hour beside the global value.** At 200 pictures per second one step is 0.00004 hours, and an ordinary short number near 24 cannot hold that well: the clock runs too fast or too slow. So count in a finer number and copy it to the global. When the global is no longer what you put there, a script wrote it: take the script's value.

### What stops it and what jumps it

| What | What the clock does | The sky |
|---|---|---|
| A menu that pauses the world | stands still | stands still |
| Waiting or sleeping | one hour per step, 1 to 24 steps | worked out after each hour |
| Prison | the same, days x 24 steps. Days = bounty / 100 (`iCrimeDaysInPrisonMod` `[measured]`), whole days only, at least 1. No health comes back | worked out after each hour; the pictures of the moons wait until the end |
| A journey on the map | hours = length of the way / his running speed / 3600 x speed of the clock; half of that on a horse | **not** worked out on the way; on arrival a new weather is there at once, see part 3 |
| A script that writes the hour | jumps | sees it at the next picture |

- One hour of waiting is 3600 / speed seconds of play for everything that counts in seconds. **At speed 0 that is a division by zero.** Take one hour, whatever the speed.
- Of a journey of 1 hour or more only the **whole hours** are counted; the rest is lost. Under 1 hour the exact part is counted.
- Whether the clock also stands during a conversation, and in the loading picture, is not certain: being measured.

### What scripts do with it

`[file]`, scripts of the main file: 77 name the hour, 44 the days passed, 13 ask the hour by command. **Only 3 write the clock.**

## 2. Which weather

### Where a climate comes from

A **climate** (`CLMT`) belongs to a world or to a room. It gives the hours of sun, the moons, the pictures of sun and stars, and a list of weathers with chances.

| Where he is | Climate |
|---|---|
| a world with `CNAM` | that one |
| a world inside another one | that of the outer world. All 30 of these take it from there `[file]` |
| a world without `CNAM` | `15F`. This is so for Cyrodiil itself `[file]` |
| a room that behaves as outside (58 `[file]`) | the room's own `XCCM` (54 of them `[file]`), else `15F` |
| an ordinary room | nothing changes; the one from before stays |

When the climate becomes **another one**, everything starts again: no change under way, no forced weather, and a new draw at once.

### Fields of a climate `[file]`

| Field | What |
|---|---|
| `TNAM`, 6 bytes | sunrise begins, sunrise ends, sunset begins, sunset ends (each in steps of 10 minutes: byte / 6 = hour); how changeable (0 to 255); moons |
| the byte of the moons | `80`: the large moon; `40`: the small moon; the low six bits: days per phase |
| `WLST` | pairs of 4 + 4 bytes: number of a weather, its chance |
| `FNAM`, `GNAM`, `MODL` | picture of the sun, picture of its glare, model of the stars |

The ones that matter most `[file]`:

| Climate | Sun rises | Sun sets | Changeable | Moons | Weathers |
|---|---|---|---|---|---|
| `15F` Cyrodiil and all without | 6 to 10 | 16 to 20 | 0 | both, 3 days a phase | clear 100 |
| `32E16` Oblivion | 3.83 to 7 | 17 to 21.17 | 255 | none | 60, 30, 10 |
| `44F57` Shivering Isles | 6 to 10 | 16 to 20 | 0 | none | fog 30, four others 10 each |
| `94041` a quest place | 6 to 10 | 17 to 20 | 174 | both, 3 days a phase | clear 50, cloudy 25, grey 25 |

- **The sum of the chances need not be 100.** That of the Shivering Isles is 70. Divide by the sum.
- Three climates need care: `6A9A1` and `C099A` have sunrise and sunset all at 0, and `9C453` has an empty list. In the first two it is **night the whole day** by the rules of part 4, apart from the first hour. Nobody sees it: their only weathers have the same light and fog at each hour `[file]`. Never divide by the length of a sunrise without looking. When no weather comes out, take weather `15E`.

### Regions

- He gets a region **only when he enters another outdoor cell**, from his place at that moment. Inside one cell it does not change.
- The regions that count: those named in the cell's `XCLR` (25,685 outdoor cells have it, 7,954 not; with the add-ons 7,964 not `[file]`), of the same world, with his place inside one of their outlines.
- If there are more: one whose weather part has the mark "goes before others" (`RDAT`, fifth byte) wins over one without; else the higher priority (sixth byte). A region with a list of weathers wins over one without. At a draw the first one found wins.
- 211 regions, 57 with a list of weathers (`RDWT`, pairs like `WLST`; the second number is the chance) `[file]`. The mark is on 30 of them. An add-on has one more, with a list.
- Going into a room keeps the region; coming out sets it anew.
- **Every region holds a weather of its own at each moment**, also those where he is not.

Examples `[file]`:

| Region of | Clear | Cloudy | Grey | Rain | Thunderstorm | Fog | Snow |
|---|---|---|---|---|---|---|---|
| most towns | 35 | 30 | 15 | 10 | 5 | 5 | |
| the town in the south-east, and four regions there | 10 | 10 | 15 | 25 | 20 | 20 | |
| the town in the north | 25 | 25 | 15 | | | 10 | 25 |
| the coast in the west | 30 | 20 | 20 | 10 | 5 | 15 | |

The Shivering Isles have regions too, so there the climate's own list counts only where no region is.

### Who wins

1. A weather **forced** by a script.
2. The weather of **his region**. Not in a room that behaves as outside.
3. The weather that the climate drew, or that a script made the usual one.

### When a new one is drawn

    hours to wait = 1 + (255 - changeable) x 22 / 255

| Changeable | Wait |
|---|---|
| 0 (Cyrodiil, Shivering Isles) | 23 hours |
| 139 | 11.0 |
| 174 | 7.99 |
| 255 (Oblivion) | 1 |

- Counted from the moment of the **last real change**, as a difference of hours modulo 24. Not while a change is under way.
- Then the climate draws, and **every region** draws, each from its own list: a random number modulo the sum of the chances, and the list is walked through from the largest chance to the smallest.
- Also at a new climate, and when there is no weather yet.

**Fault: the same weather never comes twice.** When the draw gives the weather that is there already, nothing changes, so the moment of the last change stays as it was, so at the next picture there is a new draw. This goes on until another one comes. So the shares of time are not the chances of the file:

| Six weathers of most towns | Clear | Cloudy | Grey | Rain | Thunder | Fog |
|---|---|---|---|---|---|---|
| chance in the file | 35 % | 30 % | 15 % | 10 % | 5 % | 5 % |
| share of time that comes out | 30.3 % | 28.0 % | 17.0 % | 12.0 % | 6.3 % | 6.3 % |

Worked out: `p x (1 - p)`, divided by the sum of it, for a player who stays in one region. It counts in numbers, so it **stays**. The easy way to build it: draw among the others only. The result is the same for him; the other regions are drawn once instead of many times, and nobody can see that.

**Fault: a day is lost.** The hours are counted modulo 24, so with a wait of 23 hours only the time between 23 and 24 counts. Waiting exactly 24 hours, or a long journey, may jump over it, and the weather stays for another day. **Stays.**

### What scripts order

| Command | What it does |
|---|---|
| `SetWeather W 0` | W becomes the usual weather and his region is taken away, until he enters another cell |
| `SetWeather W 1` | W is forced, until it is let go |
| `ForceWeather W` | W is there **at once**, without a change, and is the usual weather; a forced one is let go; the region is taken away |
| `ForceWeather W 1` | the same, but W is **forced** until it is let go. The usual weather is emptied, so at the next picture there is a draw, for all regions too; that is what comes back later |
| `ReleaseWeatherOverride` | lets the force go. The region's or the climate's weather comes back with an ordinary change |

- `SetWeather` also hurries: what is left of a change **that is already running** goes 5 times as fast (1 + `fWeatherTransAccel`, which is 4 `[measured]`). If nothing runs, the new change goes at its usual speed.
- `SetWeather` when there is no weather yet does as `ForceWeather`.
- A journey on the map and a new climate let the force go too.
- In the scripts of the main file `[file]`: about 30 use `SetWeather`, about 35 `ForceWeather`, 16 let go.

## 3. From one weather to the next

### How long

    length in hours = 0.01 + byte 4 of DATA / 255 x 0.98       of the NEW weather

(`fWeatherTransMin` 0.01 and `fWeatherTransMax` 0.99 `[measured]`.)

| New weather | Byte | Hours of the game | Minutes of play |
|---|---|---|---|
| clear, grey, fog, rain, snow | 255 | 0.99 | 1.98 |
| cloudy | 230 | 0.894 | 1.79 |
| thunderstorm | 173 | 0.675 | 1.35 |
| Oblivion's own | 66 | 0.264 | 0.53 |
| three made for quests | 25, 14, 0 | 0.106, 0.064, 0.01 | 0.21, 0.13, 0.02 |

    share of the new one = hours since the change began / length       never more than 1

In 8 of our saves a change was under way. In all 8 the share kept there was this one, to 0.002 `[file]`.

A new wish waits until the running change is done. After a journey it does not wait: the new weather is there at once.

### What goes along and what does not

| Evenly, by the share | By its own begin and end | At once |
|---|---|---|
| colours, both distances of the fog, wind, speed of the clouds, glare, the numbers for the eye, harm of the sun, loudness of wind and birds | rain, snow, thunder, sound of the rain | the kind (part 6) for whoever asks "is it this weather" |

The pictures of the clouds: the old one fades out by 1 − share, the new one in by the share.

### What a save keeps `[file]`

42 bytes: a length of 2, then 40 (the same in all 303).

| Bytes | What |
|---|---|
| 4 x 4 | the weather now, the one before, the usual one, the forced one; each as a place in the save's table of numbers |
| 4 | the hour |
| 4 | hour of the last change |
| 4 | share of the change |
| 4 | where he is: 0 nowhere, 1 room, 2 room that behaves as outside, 3 outside |
| 4 | marks; only the one for "hurried" (`8`) is taken back |
| 4 | the share at which the hurry began |

- His region and its weather are kept with the player.
- **The weathers of the other regions are not kept.** After loading they have none until the next draw. If he walks into one, the climate's weather counts there: in Cyrodiil that is clear. **Fault**, stays.

## 4. What a weather gives at an hour

### Fields of a weather (`WTHR`) `[file]`

37 in the main file, 3 more in the Knights.

| Field | What |
|---|---|
| `CNAM`, `DNAM` | picture of the lower clouds, of the upper clouds |
| `MODL` | model of the falling rain or snow |
| `NAM0`, 160 bytes | 10 colours x 4 times (sunrise, day, sunset, night) x 4 bytes (red, green, blue, not used) |
| `FNAM`, 4 numbers | fog: begin by day, end by day, begin by night, end by night |
| `HNAM`, 14 numbers | for the eye, below |
| `DATA`, 15 bytes | below |
| `SNAM`, 4 + 4, more than once | a sound and its sort: 0 usual, 1 rain, 2 wind, 3 thunder |

The ten colours, in order: 0 sky above, 1 fog, 2 lower clouds, 3 light from all sides, 4 sunlight, 5 the sun itself, 6 stars, 7 sky below, 8 horizon, 9 upper clouds.

`DATA`, counted from 1:

| Byte | What | | Byte | What |
|---|---|---|---|---|
| 1 | wind | | 8 | rain ends |
| 2 | speed of the lower clouds | | 9 | thunder begins |
| 3 | speed of the upper clouds | | 10 | thunder ends |
| 4 | length of the change | | 11 | how rare thunder is |
| 5 | glare of the sun | | 12 | kind: 1 pleasant, 2 cloudy, 4 rain, 8 snow |
| 6 | harm of the sun | | 13–15 | colour of the lightning |
| 7 | rain begins | | | |

An older `DATA` has 12 bytes; the lightning is white then.

### Which of the four times

With the four hours of the climate, and 1 hour more at both ends (`fDaytimeColorExtension` 1 `[measured]`; not below 0, not above 23.99):

| In Cyrodiil | What counts |
|---|---|
| 21 to 5 | night |
| 5 to 7.5 | from night to sunrise, evenly |
| 7.5 to 10 | from sunrise to day, evenly |
| 10 to 16 | day |
| 16 to 18.5 | from day to sunset |
| 18.5 to 21 | from sunset to night |

In words: the morning goes from *sunrise begins − 1* to *sunrise ends*, the evening from *sunset begins* to *sunset ends + 1*, and in the middle of each the colours are wholly those of sunrise or sunset.

- **The distances of the fog go another way**: straight from night to day over the whole morning, and back over the whole evening. They have no value for sunrise.
- First the hour within each weather, then the share between the two weathers. In this order the result is the same as the other way round.
- Colours: byte / 255, each of the three apart, never below 0 or above 1. No other curve.

### Fog

- Starts at the first distance, is full at the second, straight in between. Below 0 is allowed for the first: then there is fog at the eye already.
- Only when the second is larger than the first; else no fog.
- **An ordinary room**: distances and colours come from the cell's `XCLL`. If the end is 0 or less, or more than 163,840, it is 163,840. If the begin is 0 or less, or beyond the end, it is 0.17 x the end. The whole sky has the colour of the fog.
- **Under water**: distances of the water's record. The colour goes from its shallow to its deep one over 1,000 of depth (`fUnderwaterFullDepth` `[measured]`), outside times the sunlight. Deeper than half of that the sky is not drawn.
- When the far land is off, the fog is drawn together to how far one can see (`far`; `near` = `fNearDistance`, 10): share = (end - far) / (end - near); new begin = begin - (begin - near) x share; new end = far. In rooms too, not under water.

### The sun

Rise = *sunrise begins*, set = *sunset ends*; `fSunAlphaTransTime` 0.5 `[measured]`.

| What | Rule | Cyrodiil |
|---|---|---|
| seen | fades in from rise − 0.25 to rise + 0.25, out from set − 0.25 to set + 0.25 | 5.75 to 20.25 |
| from east to west | x from +400 to −400, evenly in that time | |
| to the side | y always 25 | |
| height | 400 − (x without its sign) | highest at 13 |
| its light goes towards | (−x, 25, −100) | |

- `fSunXExtreme`, `fSunYExtreme`, `fSunZExtreme` are −400, 25, −100 `[measured]`.
- **The light does not come from the picture of the sun.** Its height part is always −100. So the light is at most 0.97 straight down, at 13, and 14 degrees above the ground at sunrise.
- **At night the sun runs back the same way, unseen, and the light with it.** So by moonlight the shadows go from west to east. The light does not come from the moon. See part 8.
- Glare = byte share 5 x how much the sun is seen. When something stands before the sun, it gets smaller by 6 per second (`fSunReduceGlareSpeed`) down to 0.175 (`fSunMinimumGlareScale`) `[measured]`. When it would come below that it is 0 and not drawn. Free again it grows by 6 per second, from 0 on.
- In an ordinary room the direction of the light comes from the two angles in `XCLL`.

**Tried against numbers of the running game.** An earlier measurement gave, for clear weather at 8 hours, which part of the light on the ground was the sun, for red, green and blue. That gives a test without the slope of the ground: the three colours must agree on one number. At 3, 9, 12, 15 and 23 hours they do, to 1 to 3 %. **At 6, 18 and 20 hours they do not: 12, 26 and 21 % apart.** An hour that is 9 to 13 minutes off would explain most of it, as colours go fast then; so would a fault in the rule for dawn and dusk. **Decided on 27 December: the hour of that old measurement was off.** The new measurement gave the numbers themselves, and the rule for dawn and dusk is right.

### The moons

Place on the way = an angle; 90 is the highest.

    angle = (90 + speed x 60 x hours since day 1, 0:00) mod 360       hours since then = (days passed - 1) x 24 + hour

| `[measured]` settings | Large moon | Small moon |
|---|---|---|
| speed; per hour | 0.25; 15° | 0.30; 18° |
| size | 100 | 40 |
| turned to the side | 35° | 50° |
| fades in, going up | from 60 to 75 | from 65 to 80 |
| fades out, going down | from 105 to 120 | from 100 to 115 |
| seen in fact | 60 to 120, so **22 to 2 hours each night** | 65 to 115 |
| comes back after | 24 hours | 20 hours, the same hour again after 5 days |

- **Fault:** begin and end of the large moon are the wrong way round in the settings (60 and 75, where the small one has 80 and 65). So the large moon does not fade; it is there at once at 22 hours and gone at once at 2. The row "fades in" says what was meant. **Repair**: only seen.
- Before each moon there is a dark disc in the colour of the sky above, so that no star shines through the dark part. It fades 4 degrees earlier, and is never **stronger** than the stars: its strength is the smaller of the two. So by day there is none, and none when the moon is down.
- **Phase** = (days passed mod (8 x days per phase)) / days per phase, without its fraction. In Cyrodiil a phase lasts 3 days, the round 24. Both moons have the same one.
- Where it hangs from the eye, with `a` its angle and `s` 35 degrees for the large one, 50 for the small one: 512 x sin(s) to the east, 512 x cos(s) x cos(a) to the north, 512 x cos(s) x sin(a) up.
- 0 full, 1 three quarters and shrinking, 2 half, 3 one quarter, 4 new, 5 one quarter and growing, 6 half, 7 three quarters.
- The picture changes only while the moon is not seen; at a load at once.
- **Fault:** after a jump of more than 24 hours without the sky (a journey) whole days are lost for the small moon, so it stands in the wrong place until the next load. `[measured]`: a jump of two days turned it by 0 degrees, where it should be 144. Putting the clock back does the same. **Repair**: work the angle out from the clock, always.

### Stars, clouds, wind

- **Stars**: in from 18.5 to 21, out from 5 to 7.5 in Cyrodiil: the half of evening and morning that touches the night. Colour 6.
- **Clouds**: each layer shifts by `wind x seconds of play x byte share x 0.1` (`fWeatherCloudSpeedMax` `[measured]`), with byte 2 for the lower and byte 3 for the upper layer. Always in the same direction.
- **Wind** = byte share 1, mixed over the change; 0 in ordinary rooms. Trees, grass, cloth and scripts ask it. It has no direction of its own and no gusts here.

### For the eye (`HNAM`)

In order: 1 speed of the eye, 2 width of the glow, 3 rounds of the glow, 4 strength of what shines by itself, 5 light aimed at, 6 upper limit, 7 strength of what is bright, 8 from where it is bright, 9 **brightness of the sky** (1.1 if it is 0 or missing), 10 and 11 not used (0 in all 37 `[file]`), 12 the sun, 13 grass, 14 trees.

- 0 means: take the value of the `ini`, for each weather before the two are mixed. The third is a whole number, cut.
- 9 is the brightness that the part `sky` asks for: red, green and blue of dome, sun, glare, moons and clouds times this number; the stars do not take it. Only with bright light, else 1. **Fault:** during a change only the clouds go evenly from the old to the new number, the rest jumps at the end. Only seen: **repair**, let all run along.
- 12 to 14 make sun, grass and trees weaker or stronger, but **only when the picture is drawn with bright light**. 12 is 1.3 in 18 of 37 weathers, also in clear `[file]`.
- The upper limit is above 1 in 14 of the 37 `[file]`; what it does belongs to the part that draws.

## 5. Rain, snow, thunder

All of these live **inside the change** from one weather to the next. With `begin = byte 7 / 255 x 0.999` and `end = 0.001 + byte 8 / 255 x 0.999`:

| | Strength |
|---|---|
| the new weather's rain | 0 until the share passes `begin`, then (share − begin) / (1 − begin) |
| the old weather's rain | 1 − share / end, and 0 from `end` on |

| `[file]` | Begin | End | So |
|---|---|---|---|
| rain | 0.795 | 0.205 | rains only in the last 24 seconds of a change of 2 minutes; stops within the first 24 |
| snow | 0.803 | 0.197 | the same |
| thunderstorm | 0.897 | 0.103 | in the last 8 seconds of 81 |

- Number of drops = strength x the number in the model, cut to a whole one. After the change: all of them.
- From one rain to another rain it is dry in between: the old one ends at 0.2, the new one begins at 0.8.
- Not in an ordinary room and not when the eye is under water.
- How drops fall (speed, slant) is in the model's own numbers and belongs to the part that draws.

**Thunder and lightning**

- Strength: the same rule with bytes 9 and 10.
- For each thunder sound of the weather that does not sound now, at most once in 30 thousandths of a second: a chance of **1 in (byte 11 x number of thunder sounds)**.

| Two sounds `[file]` | Byte 11 | On average one stroke in |
|---|---|---|
| thunderstorm | 188 | about 6 seconds, and the length of the sounds |
| a storm of a quest | 24 | about 1 second |
| Oblivion's own | 238 | about 8 seconds |

  Worked out: two sounds, each with a chance of 1 in 376 about 30 times a second.
- With the sound comes a flash: strength as above, evenly to 0 in 0.3 seconds. It adds its colour x 1 to the sunlight, x 0.05 to the light from all sides (`fWeatherFlashDirectional`, `fWeatherFlashAmbient`, `fWeatherFlashDuration` `[measured]`) and x 1 to the lower clouds. Each of red, green and blue of all three is then cut to the lightning's own colour, also when it was above it before the flash. Only seen, so a part may leave the brighter ones as they are.
- **Fault:** while a change is running there is only the sound, no flash. **Repair.**
- **Fault:** the chance is tried once per picture, so below 33 pictures per second there is less thunder. **Repair**: count in time.
- **Fault:** byte 11 = 0 with a thunder sound would be a division by zero. No weather of the game has it `[file]`; a mod could. Take it as "never".

## 6. What else asks

The clock and the weather do nothing with these. They only answer.

| Who | What it asks | How often `[file]`, main file |
|---|---|---|
| **People who go inside for rain** | "is it raining" as a condition of a task | 114 tasks; 2 ask "is it pleasant" |
| **People by the hour** | the hour, the day of the week, the day of the month in the task itself | 3,914 of 7,209 tasks have an hour, 306 a day of the week, 75 a day of the month, none a month |
| **What they say** | the hour; rain; snow | 88; 4; 1 |
| **Lamps** | scripts that ask the hour and switch a thing on or off. Nothing is built in | 82 scripts ask the hour; 2 of them are on a lamp |
| **Stones of the moon and the like** | the hour | 20 things that can be used ask the hour and cast a spell |
| **Quests** | the hour as a condition | 4 |
| **Water** | by night another water, if its record names three (`GNAM`): mixes from *begins* to *ends* of sunrise and sunset, without the hour more that the colours have | 3 of 16 waters |
| **Windows seen from inside** | the hour, once in 10 seconds of play | |
| **Vampires** | below | |
| **Plants, goods, monsters that come back** | days passed, not the weather | |

Answers to give:

| Question | Answer |
|---|---|
| is it raining, is it snowing | yes only while rain or snow of that kind really falls: strength above 0. Kind 4 or 8. The place does not matter: in a room it is that of outside |
| is it pleasant, is it cloudy | the **share** of the weathers with that kind, 0 to 1. Kind 1 or 2 |
| which weather is it | the new one, from the first moment of the change |
| how far is the change | the share |
| how much wind | 0 to 1 |
| does time pass | 1 while the world is not paused |

One weather has a kind of 193 `[file]`: only the four lowest bits count, so it is pleasant.

**Sounds.** Those of sort 0 and 2 are as loud as their weather's share; rain as loud as its rain is strong; thunder by chance. The same sound in both weathers plays once, at the louder of the two. None in ordinary rooms or under water.

**Vampires.** Outside, and in rooms that behave as outside, from *sunrise begins* to *sunset ends*:

    harm = 2 x strength of the spell x (1 - ((12 - hour) / (12 - end))^4) x harm of the weather x (0.2 under water)

- `end` is *sunrise begins* before 12 and *sunset ends* after 12. "Harm of the weather" is byte share 6, mixed over the change.
- 2 and 0.2 are `fMagicSunDamageBaseDamage` and `fMagicSunDamageWaterScale` `[measured]`.
- For strength 1 in clear weather: 6 h 0; 7 h 1.04; 9 h 1.88; 12 h 2; 15 h 1.96; 18 h 1.37; 19.9 h 0.10. In rain a third of it (84 of 255), in a thunderstorm a tenth (25).
- `fMagicSunDamageSunHiddenScale` is never used: shade does not help. **Stays.**

## 7. Worked examples

Worked out by these rules. **Not measured.** The colours of the game's own weathers are left out here, as they are made from its files: `weather_files look` in
[tools/files](../tools/files) gives them for a game you own.

### The moons in Cyrodiil

| Days passed, hour | Phase | Large: angle, seen (old game) | Small: angle, seen |
|---|---|---|---|
| 1, 1:00 | 0 | 105, 1 | 108, 0.47 |
| 1, 23:00 | 0 | 75, 1 | 144, 0 |
| 2, 0:00 | 0 | 90, 1 | 162, 0 |
| 4, 0:00 | 1 | 90, 1 | 306, 0 |
| 5, 3:00 | 1 | 135, 0 | 72, 0.47 |

### The clock

| Before | What happens | After |
|---|---|---|
| day 27, month 7, 23.5, days 1 | 2 minutes of play at speed 30 | day 28, 0.5, days 2 |
| day 31, month 7, 23.5 | the same | day 1, month 8 |
| day 31, month 11, year 433 | the same | day 1, month 0, year 434 |
| 10.0 | a journey of 3.7 hours | 13.0 |
| 10.0 | a journey of 0.7 hours | 10.7 |
| 10.0, bounty 250 | prison | 10.0, days + 2 |

## 8. Faults of the old game

| Fault | Do |
|---|---|
| The same weather never comes twice; shares of time differ from the file | **stays** |
| Hours since the last change count modulo 24; a long wait can skip a draw | **stays** |
| The weathers of other regions are not in the save | **stays** |
| The part of an hour of a long journey is lost | **stays** |
| Shade does not help a vampire | **stays** |
| Rarity 0 for thunder, and waiting at speed 0: division by zero | **stays away**: never, and one hour |
| The large moon does not fade | **repair** |
| The small moon stands wrong after a journey | **repair** |
| No flash while a change is running | **repair** |
| Less thunder below 33 pictures per second | **repair** |
| At night the light runs back from west to east and does not come from a moon | **stays in the old look** (decided 27 December). In the prettier look it is a later choice of the user, with pictures: the light may come from the large moon there |
