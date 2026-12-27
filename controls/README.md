# Controls

From keys, mouse and pad to actions: which one is on, was just pressed or let go, how far the player turns, which way he
walks, and what tapping and holding mean.

Plain states in, plain answers out. It opens no device and no window, and reads no clock: the program says what is down
now and how long a picture took.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do. **The values of the settings and the rules marked
  `[measured]` were tried in the running game; the other rules were only read by the describing side.** What it calls
  ours was made for this project.
- [QUESTIONS.md](QUESTIONS.md): what is open, and what the part does meanwhile.

## Use

```cpp
#include "septim/controls/Choose.h"
#include "septim/controls/Holds.h"
#include "septim/controls/Pads.h"
#include "septim/controls/Strokes.h"
#include "septim/controls/Walk.h"

using namespace septim::controls;

IniText ini(bytesOfTheFile);
Settings settings;
ReadSettings(ini, settings);
Layout layout = ReadLayout(ini);

// As the system tells it. Key numbers are scan codes, 0x80 more with the extra mark.
Turned(devices, KEYS, 0x11, true);
devices.right += counts;

// A pad comes or goes:
int used = WhichPad(padsThatAreThere, count, usedBefore);
devices.pad = used < 0 ? DEVICES : padsThatAreThere[used];
FillColumn(layout, devices.pad);

// For each picture, before anything of the game runs, also while it loads:
controls.Read(devices, layout, settings);
Walk walk = GoWalk(feet, controls, WalkTilt(devices, settings), now, settings); // It presses actions: before any question.
Turn mouse = MouseTurn(devices, settings);
Turn stick = stickTurn.Go(LookTilt(devices, settings), seconds, settings);
ViewKey::Outcome key = viewKey.Go(AskNow(controls, VIEW, now), seconds, settings);
if (hePlays) // Not in a menu that stops the world, not when the game moves him or he is dead.
    ByItself(camera, Touched(controls, devices, camera, now, able, settings), seconds, settings);
if (WheelWorksNow(now))
    Wheel(camera, devices.wheel, dead, settings);
Around(camera, key.around, devices, stick, settings);
if (LooksNow(now) && !key.around)
    Look(view, mouse, stick, now.seat, stiff, settings);
StrikeNow strike = strikeKey.Go(AskNow(controls, USE, now), he, mayStrike, seconds, settings);
if (AskNow(controls, ACTIVATE, now).pressed) ...
devices.NextPicture();
```

| Header | |
|---|---|
| [Actions.h](include/septim/controls/Actions.h) | The 32 actions, the numbers of keys and buttons, the start list |
| [Settings.h](include/septim/controls/Settings.h) | The numbers, the lines of the `ini`, read and written, and the sliders |
| [Controls.h](include/septim/controls/Controls.h) | What the devices do, and the questions: down, just pressed, just let go, changed |
| [When.h](include/septim/controls/When.h) | Which action works when, Escape, and the pages of the player |
| [Walk.h](include/septim/controls/Walk.h) | Walking with keys or a stick, running, walking on by itself, turning a horse |
| [Look.h](include/septim/controls/Look.h) | Mouse and stick to angles, the borders, the camera around him |
| [Holds.h](include/septim/controls/Holds.h) | Strike, view, spell, zoom, sneaking and quick keys: tap, hold and let go |
| [Choose.h](include/septim/controls/Choose.h) | Choosing another button |
| [Pads.h](include/septim/controls/Pads.h) | Which pad is used, and who leads: pad, or keys and mouse |
| [Strokes.h](include/septim/controls/Strokes.h) | Keys for menus and typing, one by one, and the arrow of the mouse |

- **Controls always answers,** also in a menu, because menus ask too. What the player does with it goes by `WorksNow`;
  `AskNow` does both at once.
- **A menu that used a button says so** with `Controls::Take`. Then that button does nothing in the world until it is
  let go and pressed again.
- **Dropped is not let go.** What was held when another window came in front gives `dropped`, and so does a stick that
  became half of the console. No arrow flies then: `Does::TakesArrowOff`.
- **Held long, two strikes hit:** the ordinary one, and then the strong one. So it is always; in the old game it was so
  in 13 of 14 tries, and by chance the strong one took the place of the ordinary one.
- **Angles are in radian,** as the game counts them; `Degrees` turns them round. Borders and speeds in `Settings` are in
  degrees.
- **The number of pictures does not matter:** what goes with time is summed over the picture, not taken at one moment of
  it. Two seconds of a full stick turn 326.6 degrees at 5 pictures a second and at 200.
- **The `ini` keeps what is not ours:** remarks, unknown lines, blanks, line ends. A line of ours that says it already
  is left as it is.
- **Not here:** what the body does with an action; rolling aside, taking hold of a thing and waiting, which hang on the
  person and the world; letters, which the system gives; the way through menus on a pad.

## Faults of the old game

| Stays | Repaired |
|---|---|
| A file with another version than 1.8 is passed over: `ReadLayout` | The start list for a pad: `StartLayout` |
| `Slide Left` with a space does not count | A stick turns at a speed: `StickTurn` |
| Held `Run` makes him walk while he always runs: `GoWalk` | The camera around him turns as at 60 pictures a second: `Around` |
| Looking goes on with the controls off: `LooksNow` | A full stick always runs, and keys always go at full speed: `GoWalk` |
| So do holding a thing, running, the view and saving: `WorksNow` | The game presses an action, also one without a button: `Controls::Press` |
| | The slider of the mouse: `MouseOfSlider` |

## Checked

- Every table and every example of BEHAVIOUR.md that is about this part is a test.
- A million random pictures, of 0 to 3 seconds: nothing hangs on, and nothing is let go that was not pressed, but for
  the wheel, which is never let go.
- An `ini` of random pieces, 20,000 times: what was written is read again, and writing it twice changes nothing.
- Numbers that are none, endless or below 0 in devices, settings and time give finite numbers.
