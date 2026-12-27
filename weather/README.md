# Weather

The clock of the game and its weather: which hour it is, which weather, how one becomes the next, and which numbers that
gives for colours, fog, sun, moons, stars, clouds, rain, thunder and sounds.

Plain numbers in, plain numbers out. It draws nothing, plays nothing, reads no files and starts no threads. Chance comes
from outside: the same dice give the same weather.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do. Clear weather over a whole day, the change from clear to rain and back,
  and both moons were measured in the running game, and 6,778 of 6,780 numbers are as the page says. **The rest was only
  read**; each line says which.
- [QUESTIONS.md](QUESTIONS.md): nothing is open; our own choices.

## Use

```cpp
#include "septim/weather/Clock.h"
#include "septim/weather/Falling.h"

using namespace septim::weather;

Almanac almanac;   // All weathers, climates and regions. tools/files/WeatherOf.h fills it from the part records.
Settings settings; // As the game has them. Set(settings, "fWeatherTransMax", 0.5f) lays one of a player's file over it.
Clock clock(globalNumbers);
Sky sky;
Thunder thunder;

// For each new room or land:
GoTo(sky, Where::Outside, climateOfTheOutermostWorld, RegionAt(almanac, regionsOfTheLand, world, x, y), settings);

// For each picture, unless a menu stops the world:
clock.Go(seconds);
Update(sky, clock.Hour(), almanac, dice, settings);
Look look = LookNow(sky, almanac, eyeOfTheIniFile, settings);
for (const Stroke& stroke : Go(thunder, sky, almanac, seconds, soundsStillHeard, dice, settings))
    Play(stroke.sound, stroke.strength);
LightUp(look, thunder, settings);

// Waiting, sleeping and prison: each hour by itself.
clock.PassHour();
Update(sky, clock.Hour(), almanac, dice, settings);

// A journey: no script forces a weather any more, and the new one is there at once.
clock.Travel(HoursOfJourney(length, runningSpeed, clock.values.speed, rides));
GoTo(sky, ...);
Update(sky, clock.Hour(), almanac, dice, settings, true);
```

| Header | |
|---|---|
| [Clock.h](include/septim/weather/Clock.h) | The six global numbers, the finer hour, waiting, prison, journeys |
| [Weather.h](include/septim/weather/Weather.h) | What a weather, a climate and a region are |
| [Sky.h](include/septim/weather/Sky.h) | Which weather, the draw, the change, what scripts order, what a save keeps |
| [Look.h](include/septim/weather/Look.h) | Colours, fog, sun, moons, stars, clouds |
| [Falling.h](include/septim/weather/Falling.h) | Rain, snow, thunder, sounds, and the answers for whoever asks |
| [Settings.h](include/septim/weather/Settings.h) | The numbers, 19 of them by their name in the game |

- **Anybody may write `clock.values`** at any moment. The clock goes on from there. The global numbers of the game are
  the same six: copy them in and out.
- **How an hour becomes a share** of sunrise, day, sunset and night stands in one function, `SharesOf`, with one table
  in the tests. Dawn and dusk were measured, and are right.
- **The light at night** runs back from west to east, as in the old look. `SunNow::light` is the one place for another
  choice.
- **To the part [sky](../sky)** go `look.colours[NEAR_HORIZON]`, `[LOW]` and `[HIGH]`, the tints of clouds, sun and
  stars, `sky.share` as the share of the second picture, and `CloudsMoved` as what is added to the picture place.
  `look.brightness` is the brightness that it asks for, for all but the stars. It is 1 without bright light:
  `Settings::brightLight`.
- **Water** that is another one at night goes by `WaterOfDay`, which has other hours than the colours and the fog.
- **Rooms:** light and fog of an ordinary room are its own: `FogOfRoom`. The weather goes on meanwhile.
- **Not here:** whether time passes at all, which the caller knows; the light through windows; where the light of a room
  comes from.

## Faults of the old game

| Stays | Repaired |
|---|---|
| The same weather never comes twice: `Update` | The large moon fades: `Settings::largeMoon` |
| Hours since a change count modulo 24: `HoursSinceChange` | The small moon stands right after a journey: `MoonAt` |
| The weathers of other regions are not in a save: `SavedSky` | A flash also while the weather changes: `Go` |
| The part of an hour of a long journey is lost: `Clock::Travel` | As much thunder with few pictures: `Go` |
| Shade does not help a vampire: `SunHarm` | Rarity 0 is never, and an hour at speed 0 is an hour |
| At night the light runs back: `SunAt` | The brightness of the sky goes evenly in a change: `Mixed` |

## Checked

- With `weather_files` in [tools/files](../tools/files), on the files of a game: every weather, climate and region is
  read; every weather at every hour of every climate, and on the way to every other one, gives good numbers. All 390
  numbers in the tables of the describing side that rest on the game's own weathers come out.
- Who stays in a town for 20,000 days gets the shares of time that BEHAVIOUR.md works out, to 0.4 of a hundred.
- A year at speed 30 and one at speed 10,000 have 365 days; 200 pictures a second and 20 give the same hour, to a
  thousandth.
- Strange numbers, 20,000 times six steps: always finite, and always an end.
