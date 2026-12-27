# The controls: what this part must do

The page of the describing side of 27 December 2026, its parts 1 to 9. It stops where an action is known and the look is a number of degrees.

- `[file]`: seen in the game's own files (the `ini` that is shipped, and one the running game wrote).
- `[measured]`: the running game gave it. The values of settings come from there.
- `[code]`: only read, not tried. **Where a line or a table has no mark, it is `[code]`.**
- **Ours**: our own way, made for this project. It was not in the game of 2006. The rest is the game's.

**Faults of the old game.** What counts in numbers, order or saves **stays**; what is only seen or heard is **repaired**. They are marked **Fault** and listed in part 9.

This page ends where an action is known and the look is a number of degrees. What the body does with it (steps, strikes, spells) belongs to other pages; only the rules about *holding, tapping and letting go* are here.

## In short

1. There are 32 actions. 29 stand in the `ini`, three are fixed.
2. Each action has one key, one mouse button and one pad button. It is on when **any** of them is on.
3. Everything is read **once per picture**, at one place. All questions in that picture get the same answer.
4. Four questions: is it down now, was it just pressed, was it just let go, did it change.
5. Key numbers are those of 2006. They stand in the `ini` and in mods, so they stay.
6. The mouse turns 0.002 radian per count, left/right and up/down alike. Time does not play a part.
7. A stick turns at a speed, so there time does play a part. Full: 172 degrees per second.
8. Up and down stops at 89 degrees. Left and right goes round.
9. In a menu the player stands still. Menus take the keys themselves, by a list of key strokes and not by actions.
10. The pad needs its own way through menus. That way is ours.

## 1. The actions

Key numbers are hexadecimal. They are the scan codes of a PC keyboard; keys with an extra mark (arrows, right Ctrl, right Alt, Insert and so on) have `80` added.

| Nr | Name in the `ini` | Key `[file]` | Mouse `[file]` | Pad (ours) | What |
|---|---|---|---|---|---|
| 0 | `Forward` | `11` W | | left stick | walk |
| 1 | `Back` | `1F` S | | left stick | |
| 2 | `SlideLeft` | `1E` A | | left stick | step left; on a horse: turn |
| 3 | `SlideRight` | `20` D | | left stick | |
| 4 | `Use` | | 0, left | RT | strike, draw the bow |
| 5 | `Activate` | `39` space | | A | open, take, talk |
| 6 | `Block` | `38` left Alt | 1, right | LT | block; with a drawn bow: zoom |
| 7 | `Cast` | `2E` C | | RB | spell or scroll |
| 8 | `Ready Item` | `21` F | | X | weapon out or away |
| 9 | `Crouch/Sneak` | `1D` left Ctrl | | click left stick | on and off |
| 10 | `Run` | `2A` left Shift | | full left stick | as long as held |
| 11 | `Always Run` | `3A` Caps Lock | | | on and off |
| 12 | `Auto Move` | `10` Q | | | on and off |
| 13 | `Jump` | `12` E | | Y | |
| 14 | `Toggle POV` | `13` R | 2, middle | click right stick | tap and hold differ |
| 15 | `Menu Mode` | `0F` Tab | | B | open and close the menus |
| 16 | `Rest` | `14` T | | Back | wait |
| 17 | `Quick Menu` | `3B` F1 | | | nothing asks for this action; see part 5 |
| 18 to 25 | `Quick1` to `Quick8` | `02` to `09`, keys 1 to 8 | | cross, 8 directions | quick keys |
| 26 | `QuickSave` | `3F` F5 | | | |
| 27 | `QuickLoad` | `43` F9 | | | |
| 28 | `Grab` | `2C` Z | | LB | hold a thing |
| 29 | fixed | `01` Escape | | Start | pause menu |
| 30 | fixed | `29`, left of 1 | | both sticks clicked | console |
| 31 | fixed | `B7` Print Screen | | | picture of the screen |

- Ours: `iConsoleKey` in the `ini` moves the console to another key. Start value 41, that is `29`.
- The game also had a start list for a plain joystick: buttons 0 to 10 are sneak, jump, ready, activate, menus, view, cast, grab, block, strike, wait; the cross gives the quick keys. **Fault**: that list fits no pad of today. Take the column "Pad".

### Names for a pad button

Buttons of a known pad: 0 A, 1 B, 2 X, 3 Y, 4 LB, 5 RB, 6 Back, 7 Start, 8 left stick, 9 right stick, 10 LT, 11 RT. Directions of the cross: `20` up, then one more for each 45 degrees clockwise, to `27`. (Ours, but these numbers stand in the `ini` of players now.)

## 2. How the `ini` keeps them

Part `[Controls]`. One line per action: name = a hexadecimal number of eight digits.

| Digits | What |
|---|---|
| 1, 2 | button of an unknown pad, **plus one**; 0 = none (ours; the game always wrote 00) |
| 3, 4 | key |
| 5, 6 | mouse button |
| 7, 8 | pad button |

`FF` in the last three means none. Nothing is wrong with a line that says `FF` everywhere: the action then has no button.

**Examples `[file]`.**

| Line | Read as |
|---|---|
| `Block=003801FF` | key `38`, mouse 1, no pad |
| `Use=00FF00FF` | no key, mouse 0, no pad |
| `Activate=00390000` | space, **left mouse button too**, pad button A. Zero is a button, not "none" |

**`fVersion` must be exactly 1.8**, or not one line of the actions is read and the start list stands. The next save then writes 1.8 and all lines.

- The `ini` that is shipped says 1.7 `[file]`. So on a new computer its lines are skipped. Nobody notices, as they are the same as the start list.
- The shipped file has `Slide Left` and `Slide Right`, with a space. The last version of the game reads and writes them **without** a space `[file]`. An old file can hold both; only the one without counts.
- A line that is missing: that action keeps its start keys.
- Saving writes `fVersion` and all 29 lines. It happens when the player leaves the menu of the controls.

### The other settings

| Setting | Start | What |
|---|---|---|
| `fMouseSensitivity` | 0.002 `[file]` | radian per count |
| `bInvertYValues` | 0 `[file]` | mouse and stick up/down turned round |
| `bUse Joystick` | 1 `[file]` | 0: no pad is read |
| `iLanguage` | 0 `[file]` | which letters the keys give when typing: 0 English, 1 German, 2 French, 3 Spanish, 4 Italian. Not the keys of actions |
| `iJoystickMoveLeftRight`, `iJoystickMoveFrontBack` | 1, 2 `[file]` | number of the axis: 1 X, 2 Y, 3 Z, 4, 5, 6 the turning ones |
| `iJoystickLookLeftRight`, `iJoystickLookUpDown` | 3, 6 `[file]` | the same. The menu can swap both sticks: it swaps these numbers |
| `fJoystickMoveFBMult`, `...LRMult` | 1.0 `[file]` | times the tilt, for walking |
| `fJoystickLookUDMult`, `...LRMult` | 0.0020 `[file]` | times the tilt, for looking. See part 4 |
| `bBackground Mouse`, `bBackground Keyboard` | 0 `[file]` | read on while another window is in front. We do not read on |
| `fJoystickLookSensitivity` | 0.002 | ours: the stick apart from the mouse |
| `fJoystickLookAccelStart`, `...AccelTime` | 0.5, 0.4 | ours, part 4 |
| `bAnalogMovement` | 1 | ours, part 3 |
| `bSwapJoystickLookAxes` | 0 | ours: for a pad that gives both axes of the look the wrong way round |
| `MenuTransferOne`, `MenuTransferAll`, `MenuDropOne`, `MenuDropAll` | `001DFF04`, `002AFF05`, `001DFF08`, `0038FF05` | ours: keys to hold in lists of goods. Same eight digits |

The slider of the mouse in the menu, p from 0 to 100:

- the game: 0.0005 + p x 0.000095, so 0.0005 to 0.01. The start value sits at 16.
- ours: 0.0005 x 20^(p / 100). The same ends, the start value sits at 46.
- the stick, ours: 0.002 x 4^((p − 50) / 50), so 0.0005 to 0.008.

### Choosing another key

- Can be chosen: actions 0 to 16 and 26 to 28. Not: `Quick Menu` and the quick keys. (Ours: with our pad columns the four walking actions have no pad button to choose; the stick does them.)
- Refused as a new key: Escape, the console key, Print Screen, 1 to 8, F1 to F4. A sound tells him so and it goes on waiting.
- **A button belongs to one action per device.** Was it in use? Then the two actions swap: the other one gets the button this one had.
- Escape while waiting for a mouse or pad button: that action gets none there. While waiting for a key: nothing changes.
- "Back to the start" asks first, and then puts back the start list (the game: of the device shown; ours: of all).

## 3. Down, pressed, let go

Once per picture, before anything of the game runs: the states of the last picture are put aside, the new ones are read. Then:

| Question | Yes when |
|---|---|
| down | on now |
| just pressed | on now, off in the last picture |
| just let go | off now, on in the last picture |
| changed | one of the last two |

- **Just pressed is true for one picture, and in that picture "down" is true too.** Whoever wants "as long as he holds it" may ask only "down".
- A key pressed and let go *between* two pictures counts as pressed for one picture. It is never lost (ours; the old way could lose it).
- With two buttons on one action each is asked for itself. Holding the key and tapping the mouse button gives "just pressed" again.
- **The wheel** is mouse button 8 (up) and 9 (down). It is on in each picture in which the wheel moved, whatever the question; never "let go". So an action on the wheel cannot be held.
- **A direction of the cross**: only the exact direction counts. Going from up to up-right ends the first and begins the second. In the game's own way every question gets yes as long as it is held.
- **The triggers** are buttons that are on from 30 of 255.
- Another window in front: nothing is on, the mouse has not moved. What was held is **dropped**, which is not "let go": no strike, no arrow, no quick key used. The fight can put the arrow back. (Ours, decided on 27 December.)
- **Both sticks clicked** open only the console. When the second one comes in while the first is still held, sneaking goes back to what it was, and letting go does not change the view. Sneaking itself comes at the press, without waiting. (Ours, decided on 27 December.)
- While the game loads or waits, the same reading goes on in the loop that waits. So nothing pressed there comes out later.

**The game can press an action itself**, for one picture. It uses this for: the stick that walks (forward, back, left, right, run), always running, walking on by itself. Everything after it in that picture sees the action as down. It does this through a button of that action, so an action **without any button cannot be pressed by the game**: a stick then does not walk. **Fault, repair**: press the action, not a button.

## 4. From counts and tilt to degrees

### Mouse

    turn  = counts left/right x fMouseSensitivity     (radian, right is more)
    look  = counts up/down    x fMouseSensitivity     (radian, down is more)

- Both ways the same. No time in it, no smoothing, no speeding up.
- `bInvertYValues` turns the sign of up/down round. It does so for the stick as well.

**Examples.** 100 counts to the right: 0.2 radian, 11.5 degrees. Once around: 3142 counts. From straight ahead to the border below: 777 counts.

### Stick, ours

Tilt goes from −100 to 100 on each axis. The first tenth is dead; the rest is stretched so that it begins at 0 and still ends at 100.

    1. if one axis is less than 0.15 of the other, it becomes 0     (within 8.5 degrees of an axis)
    2. speed = tilt x multiplier                                    (0.25 left/right, 0.15 up/down)
    3. speed x share; share goes evenly from 0.5 to 1 in the first 0.4 s that the stick is not at rest
    4. turn = speed x seconds x 60 x fJoystickLookSensitivity

| Full tilt | Speed |
|---|---|
| left/right | 100 x 0.25 x 60 x 0.002 = 3.0 radian = 172 degrees per second |
| up/down | 1.8 radian = 103 degrees per second |

- A multiplier in the `ini` below 0.05 is taken as 0.25 or 0.15. That is so with the shipped file.
- Back to rest for one picture: the share starts at 0.5 again.
- The pad and the mouse add up.

**The game's own way**, not to be made again: tilt x multiplier, without its fraction, was added to the counts of the mouse in each picture. **Fault**: so it turned faster with more pictures per second; and with the shipped 0.0020 a full tilt gave 0.2, without its fraction 0, so the stick did **not turn at all**.

### Borders

| | Up | Down |
|---|---|---|
| on foot | 89 degrees | 89 degrees |
| on a horse | 89 | 40 (`fMountedMaxLookingDown` `[measured]`) |
| on a chair | 89 | 40 (`fSittingMaxLookingDown` `[measured]`) |

- It stops hard at the border. What is too much is lost: the first count back moves at once. No slowing down near it.
- Left and right goes round, 0 to 360.
- Sitting, also on a horse: the body stays, the head turns at most 90 degrees to each side. **Getting up throws that turn away**: he stands as the chair or the horse stood, not as he looked. With a chair it is 0 at the key, with a horse when he is off. The look up and down stays. Sitting down puts it at 0 too. (The jump of the picture is only seen; the camera may go there smoothly.)
- The step of one picture is not held to a size. One very large step is taken whole.

### When turning does nothing

| When | Left/right | Up/down |
|---|---|---|
| dead, dying, knocked out | no | yes |
| staggering after a hit | no | yes |
| moved by the game itself (some scenes) | no | yes |
| on the way to or from a chair or a bed | no | yes |
| a script switched the controls off | **yes** | **yes** |
| a menu that stops the world | no | no |

### The camera

| | Rule |
|---|---|
| wheel, third person | distance − wheel x `fVanityModeWheelMult` (0.1). One notch is 120, so 12 units |
| nearer than `fVanityModeWheelMin` (30) | he goes to first person |
| farther than `fVanityModeWheelMax` (600) | stays there |
| wheel back in first person | third person, at the distance he had last, at least 50. The way of this turn of the wheel is not added, not of one notch and not of more `[measured]` |
| wheel forwards in first person | nothing |
| the distance at the start of the game | 150 (`fVanityModeWheelDefault`) |
| sitting down, getting up, getting on or off a horse | makes it 300 at least (`fVanityModeForceDefault`), and it stays so |
| dead | not nearer than 75 (`fVanityModeWheelDeadMin`) |
| turning around him (view key held) | per second: counts x 30 degrees left/right, x 10 up/down (`fVanityModeXMult`, `...YMult`) |

All `[measured]` values. **Fault**: in the last row counts are multiplied by the time of a picture, though counts have the time in them already. So with more pictures per second the camera turns slower for the same movement of the hand. It is only seen, so repair it: take the value at 60 pictures per second, counts x 0.5 and x 0.167 degrees.

**Nothing touched for 120 seconds** (`fVanityModeAutoDelay` `[measured]`): the camera goes slowly round him by itself. With `t` = seconds that it goes round, in degrees:

    left/right = direction he looks − 7 x t          (to the left)
    up/down    = 22 x sin(2 x T)                     (more than 0 looks down)

- 7, 2 and 22 are `fVanityModeAutoXSpeed`, `fVanityModeAutoYSpeed` and `fVanityModeAutoYDegrees`. The 2 is **not** a speed of the camera but of the angle in the sine: a whole swing takes 180 s, the highest point comes after 45 s. A round takes 51.4 s.
- `T` counts all seconds of going round since the game was started. It does not begin at 0 again the next time; left/right does.
- The very first picture shows his own look up/down, and the next one jumps to the sine. **Fault**, only seen: leave that first picture out.
- The distance is the one he had. The wheel still changes it, and does not end the going round.

What counts as touching. It puts the 120 seconds back to 0 and ends the going round:

| Counts | Only when |
|---|---|
| the mouse or the stick that looks | it moved in this picture |
| walking in any of the four directions | also by the stick, and by `Auto Move` |
| wheel | he is **not** going round |
| `Use` | pressed, or held with the weapon out. It strikes in that same picture; with a bow it only ends the going round |
| `Block` | when he begins to block and when he stops. Holding it does not count |
| `Cast` | pressed or held, with a spell chosen and the arms free. Also when the spell then fails |
| `Jump` | pressed and allowed (weight, not in a strong strike) |
| `Toggle POV` | pressed, held and let go |
| `Activate` | pressed and allowed, also with nothing to activate |

- Does not count: ready item, sneaking, `Run` alone, `Always Run`, `Grab`, quick keys, waiting, all menus, saving, loading, Escape, console, picture.
- The 120 seconds count only while he plays: not in a menu that stops the world, not when the game moves him (sitting down, getting up), not when he is dead. Sitting: strike, block, spell and jump are not looked at, so they do not count then.

### Turning and the body

How strongly the legs show the turn is a share: |turn| / (24 x `fMouseSensitivity`) in a picture of 1/60 second, at most 1.5. With a stick that walks sideways: |tilt| x 0.02, at most 1.5.

## 5. What a held key does

| Action | Tap | Hold |
|---|---|---|
| walking | | as long as held. Forward and back together: both are set; the page on walking says what wins |
| `Run` | | runs as long as held |
| `Always Run` | turns round. Kept in the save | |
| — with it on | | held `Run` makes him **walk** |
| `Auto Move` | turns round | |
| — with it on | | forward, back or a side step that is **down** ends it, see below |
| `Crouch/Sneak` | turns round. Not on a horse, not paralysed, not held by a script | |
| `Ready Item` | turns round, only when he can move and does nothing else with his arms | |
| `Use` | a strike; weapon away: takes it out | see below |
| `Block` | | as long as held |
| `Cast` | casts | casts again as soon as he can. **After one that fails** (not enough magicka) it waits until the key is let go |
| `Jump` | jumps. During a strike only from Acrobatics 25, during a strong one never, and not when he carries too much | nothing |
| `Jump` with `Block` held | rolls aside, from Acrobatics 50, and only with nothing under the cross-hair | |
| `Toggle POV` | shorter than 0.5 s (`fVanityModeDelay` `[measured]`): other view, **when let go** | from 0.5 s: camera turns around him, until let go |
| `Activate` | once | nothing |
| `Grab` | | holds the thing as long as held. Only a new press takes one |
| `Rest`, `Menu Mode`, saving, loading | once | nothing |
| quick keys | done **when let go** | shows what is on it |

**`Auto Move`.** In each picture, in this order `[code]`, tried `[measured]`:

1. `Auto Move` just pressed: turn it round.
2. Is it on, and is forward, back or (not on a horse, as that steers) a side step **down**? Then it is off.
3. Is it still on? Then forward is pressed for him.

So a press while he holds forward turns it on and off again in one picture, and when he lets forward go, he stands. This counts in play. A **stick** that walks is looked at later in the picture, so it does not end `Auto Move`: he walks on, and the stick adds its direction.

**Striking.**

- Weapon away: a press takes it out. This press does not strike. As long as the arms take the weapon out or put it away, `Use` is not looked at. If he holds when that is over, also by a later press, the clock below runs from 0, and after more than 0.3 s a strong strike comes at once, without an ordinary one. A tap in that time is lost. A bow that is held is drawn at once. `[measured]`
- A press starts an ordinary strike at once. As long as he holds, a clock runs. At **more than 0.3 s** (`fPowerAttackDelay` `[measured]`; the border too) a **strong strike** is chosen, in the direction he walks. If he let go before, it stays an ordinary one.
- **Held long, the ordinary strike hits first, and the strong one follows and hits too** `[measured]`: the ordinary one hits 0.5 to 0.6 s after the press, the strong one begins 0.6 to 0.7 s after the press, at the point where the next strike may follow, and hits 0.33 s later. In the old game the ordinary strike waits in its first picture while he holds, but that ends by itself after 0.1 to 0.3 s. Once in 14 times it was still waiting at 0.3 s; then the strong one took its place and only that one hit. That was chance. **Decided on 27 December: the first way, always.**
- Ours (`iGFAttackOnPress`, a whole number, 0 at the start, in the player's `Oblivion.ini`, part `[GameFeel]`): when it is 1, the strike runs on while he holds. Held past 0.3 s before the hit, the strong strike takes its place at once; past the hit, it is kept and comes after it. It works only while `iGFEnabled` and `iGFMelee` are not 0 and `iGFMeleeStrength` is more than 0, and it can change while playing. The part gets one yes or no from the game, with these conditions in it.
- A press during a strike is kept: the next strike follows without a gap. One is kept, never two; pressing once more changes nothing. Not when he sneaks. While it is kept the clock does not run, however long he holds. The kept one begins as an ordinary strike, and from there the clock runs if he still holds.
- During a strong strike a press is kept too. That next strike comes when the strong one is over, not at its point of following.
- **He keeps holding after a strong strike:** the clock stands still during it. When it is over the clock starts from 0, and after more than 0.3 s the next strong strike comes, without an ordinary one before it. So it goes on until he lets go or something forbids it. `[measured]`
- Swimming, or in the air with Acrobatics below 50: a long hold gives an ordinary strike. Carrying too much: no strong strike. Staff: neither.
- Bow: held is drawn, let go is shot. From letting go until the arrow leaves the bow, `Use` does nothing: a tap is lost, no press is kept for a bow. From the moment that the arrow leaves, he draws again at once if the button is down, whenever he pressed it; the rest of the movement is cut off. Without an arrow nothing happens.
- When the game itself made him let go of the bow (somebody speaks to him), nothing counts until he has let go of the button and his arms do nothing.
- A strike ends blocking.

**Bow and `Block`.** With an arrow on the string a *new* press of `Block` zooms, until let go.

**Horse.** Left and right turn it: the speed grows by 80 degrees per second each second, to at most 45 per second (`iHorseTurnDegreesRampUpPerSecond`, `iHorseTurnDegreesPerSecond` `[measured]`), and all that **times 1.5 with keys**, so 67.5 per second `[measured]`. Full after 0.56 s. With a stick: times |tilt| x 0.02 in place of 1.5, at most 1.5; so 45 at half tilt and 67.5 from three quarters on. Jumping only when going forward and nothing else.

Each side has a speed of its own. Per picture, for each side: down? Then its speed grows, to its border, and the horse turns by it. Not down? Then its speed is 0 at once.

| What he does | The horse |
|---|---|
| both keys in the same picture | does not turn |
| left at full speed, then right too | turns left ever slower, and straight on after 0.56 s |
| and then lets left go | turns right at full speed at once, as the right side has grown already |
| lets left go and presses right after it | from 0 |

### Walking with a stick

| | The game | Ours |
|---|---|---|
| direction | 8 directions | the angle of the stick (`bAnalogMovement`); on a horse 8 |
| speed | the largest of both tilts x 0.02, at most 1: full from half tilt | the same |
| running | a tilt above 98 | tilt of both axes together 90 or more |
| `Always Run` | full tilt then walks (**Fault**) | does not count for the stick |
| keys after the stick | keep the speed of the last tilt (**Fault**) | full speed |

## 6. Which actions work when

"Menu" here means one that stops the world (goods, map, talking, a message, pause).

| Action | World | Menu | A script switched the controls off |
|---|---|---|---|
| walking, sneaking | yes | no | he stands. But sneaking still turns round |
| looking | yes | no | yes |
| strike, block, cast, jump, quick keys, ready | yes | no | no |
| activate, wait, grab | yes | no | activate and wait no; **grab yes** |
| `Always Run`, `Auto Move`, view, wheel | yes | no | yes |
| `Menu Mode`, F1 to F4 | opens | closes | no |
| Escape | pause menu | see below | yes |
| console | yes | yes, not in the main menu | yes |
| quick save, quick load | yes | a line of text that it cannot now | yes; saving has its own rules |
| picture of the screen | yes | yes | yes |

- **Controls switched off** is a command of scripts (`DisablePlayerControls`, `EnablePlayerControls`). It also hides the health bars and the cross-hair and shows black bars above and below. It is kept in the save.
- Sitting: no strike, block, spell or jump, but quick keys work. Knocked out, paralysed, dead, staggering: none of them.
- Holding a thing with a spell or dragging one out of his goods: no strike, block or spell.
- **`Menu Mode`** opens only when no other menu is open and he is not dead. It opens on the page of last time. An arrow on the string is taken off.
- **F1 to F4** are fixed and are not actions: F1 himself, F2 goods, F3 magic, F4 map. The key of the page shown closes the menus; another one changes the page.
- **Escape**: closes the list of saves if that is open, else the pause menu if that is open, else opens the pause menu. In the main menu it does nothing. Some messages do not allow it.
- **Quick keys in the list of goods or magic**: held while pointing at a thing puts it on that key. Outside: letting go uses it.
- `Activate` ends being invisible, also if there is nothing to activate.
- `Rest` is refused, and the first that is true gives the text: in prison, fighting, trespassing, an alarm, deep under water, an enemy near, in the air, a room where waiting is not allowed.
- `Grab`: the thing under the cross-hair, if his strength x 2 (`fGrabPower` `[measured]`) is at least its mass. It must be let go before he can take another.

## 7. Keys in menus and when typing

Menus do not ask actions. They get a **list of strokes** (at most 32, more are lost), each one key down or key up, in order.

- Held, only Backspace, Delete, left and right repeat: after 0.5 s, then every 0.05 s (`fKeyRepeatTime` 500, `fKeyRepeatInterval` 50, in thousandths, part `[Interface]`). Letters and up/down do not.
- One stroke per picture is used. The list is emptied when a menu took one as a button, and when the console opens or closes.
- Enter is the button "yes" when the mouse does not move. Arrows go from one thing to the next. Shift with left or right goes a page.
- The key of the console is never typed. `|` cannot be typed.
- Mouse in menus: one count is one point of the screen. Ours: on a screen higher than 1080 points, times height / 1080, with the fraction kept.

## 8. The pad

The game for the PC had only the plain joystick: a start list, one axis for each way, no way through menus but the mouse. **Everything here is ours.** Part of it follows the version of the game for the Xbox 360: the layout of the buttons, and that menus know which button they have.

### Which pad

- A pad that the system knows as a game controller uses the column "Pad" of part 1. An unknown one ("Joystick" in the menu) has a column of its own. A pad never uses both. Of the unknown ones only the first counts.
- A column without any button gets the start layout as soon as such a pad is there. One button chosen by the player is enough to leave the column alone.
- An unknown pad: buttons in the order A, B, X, Y, LB, RB, LT, RT, Back, Start, left stick, right stick.
- Pads may come and go while playing.
- Start and both sticks clicked cannot be chosen.

### Who leads

The device used last decides which hints are shown, and whether the arrow or the lit row is there.

- To the pad: a button, or a stick outside its rest.
- To keys and mouse: the mouse moved more than 3 counts in one picture, the wheel, a new key or mouse button.
- Pictures of buttons follow the make of the pad: Xbox, PlayStation, Nintendo, Steam Deck.

### In menus

| Button | What |
|---|---|
| A | click |
| B, Back | back. In a message with one button: that button |
| cross, left stick | next thing in that direction |
| right stick | moves the arrow |
| LT, RT, LB, RB, X, Y | what that menu says beside the picture of the button |
| Y held, with the cross | puts the thing on a quick key, when the cross is let go |
| B with the menus open | closes them |

- **A button that did something in a menu does nothing in the world until it is let go.** B closes the menus and does not open them again.
- The left stick counts as a direction from 49 % of its way and lets go below 34 %. Only the stronger axis counts.
- Held direction: at once, again after 0.35 s, then each 0.12 s; held 1.5 s: each 0.05 s.
- Which thing is next: the way in the direction plus **twice** the way beside it; the smallest wins. It must lie past the edge of the thing he is on. Left and right stay in the row.
- Writing: a keyboard on the screen, for a line of text and for the console.
- An unknown pad: its first button is the left mouse button in menus, its stick moves the arrow.

## 9. Faults of the old game

| Fault | Counts or seen | Do |
|---|---|---|
| start list of a joystick fits no pad of today | seen | repair: our layout |
| stick turned faster with more pictures, and with the shipped file not at all | seen | repair: a speed |
| camera around him turns slower with more pictures | seen | repair |
| full stick with `Always Run` walks | seen | repair |
| keys walk at the speed of the last tilt | seen | repair |
| an action without a button cannot be pressed by the game | seen | repair |
| slider of the mouse: start value at 16 of 100 | seen | repair, same ends |
| shipped file has `fVersion` 1.7 and `Slide Left` with a space | file | stays: skip as the game does |
| `Always Run` turns `Run` round | plays | stays |
| looking still works with the controls off | plays, scenes count on it | stays |
| grab, running, view and saving still work with the controls off | plays | stays |
