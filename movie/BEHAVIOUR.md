# Movie: what the part must do

For whoever builds the new movie part. This page describes behaviour only. It is all you need, together with FFmpeg's
public documentation and a copy of the game to try movies from. Do not read Septim's or viblivion's source.

Source tags: `[code]` found in the present program by the describing side and written down as behaviour, `[measured]`
measured in the running game, `[file]` read from a movie file, `[own]` our own choice. A `[code]` fact becomes
`[measured]` once the check for movies has confirmed it.

## The movies

The game keeps its movies in `Data/Video`. A mod may replace or add files. `[code]`

| Movie | When it plays | Skippable | Loops |
|---|---|---|---|
| Publisher and studio logos, a legal page | At start, one after another | Yes, and that skips the rest too | No |
| The Oblivion logo | After the logos, before the main menu | Yes | No |
| The moving map | Behind the main menu | No, it is a background | Yes |
| The credits background | Behind the credits | No, it is a background | Yes |
| The story intro | When a new game starts | Yes | No |
| The story ending, and movies of mods | When a script asks | The script decides | No |

The test game's nine files are Bink 1, 1280x720, 29.97 frames a second. Four have a sound track, stereo at 44.1 kHz;
the others have none. `[file]` Other sizes, rates and mono sound occur in mods and older copies of the game.

## What the part gets and gives

The game asks, the part answers. `[own]`

- **Open** a file by path. Answer: a movie, or "cannot play this" with a reason for the log. A file may be missing,
  empty, cut off or no movie at all.
- **Facts:** width, height, frames in the file, frame rate, whether it has sound.
- **Is a new picture due?** Asked many times per picture. The answer must come at once; it never waits for decoding.
- **The current picture:** pixels in 32-bit BGRA with their row length, valid until the next picture is taken.
- **Pause and resume.** Sound stops and starts with it, and no time passes while paused.
- **Close,** at any moment, also right after opening and while decoding.
- **Numbers for the log:** pictures decoded, shown and dropped, the largest delay, seconds of sound played.

Sound goes to a small interface that the game fills in: take samples (it may take fewer than offered), tell how many
have been played, start, stop. Samples are interleaved 16-bit. The part uses the first sound track and at most two
channels.

## Timing

- The first picture is ready before the clock starts, so nothing black shows first. `[code]`
- With sound, the clock is the sound: the picture follows what has really been played. Without sound it is a steady
  timer. `[own]`
- A picture that is late because the next one is already due is dropped, never the first one. `[own]`
- After a stall of one second the picture is within 100 ms of the sound again, without playing faster. `[own]`
- A looping movie goes on from its last to its first picture without a gap; its sound does the same. `[code]`
- A file that breaks off ends at its last good picture, as if the movie were that long, and says so in the log. A
  looping one then starts again. `[own]`
- The end of a movie is its last picture shown for its full time, and its sound played out. `[own]`

## Place on the screen

- Pixels are square: the proportions of the file are kept. `[code]`
- A movie that plays by itself fits inside the window, centred, with black around it. `[code]`
- A background fills the window, centred, and what sticks out is cut off. `[code]`
- The window can change size while a movie plays. The next picture is placed for the new size. `[code]`

The part gives the rectangle for a movie size, a window size and one of the two ways. Drawing is the game's work.

## Around a movie, done by the game

Good to know, not part of the work: the game mutes its own sound and music during a movie, reads the skip keys, holds
a background movie while another plays on top of it, and tells co-op guests about a script's movie before it starts.

## Limits

- One movie plays at a time, but a second may be open and paused. Closing one never affects the other.
- Decoding runs on a thread of its own. The part starts at most two threads per movie.
- Memory: at most four pictures and one second of sound per movie, whatever its length.
- Decoding uses FFmpeg's public interface, version 5 and later, as a separate library.
- C++17, no other dependencies, builds with MSVC, GCC and Clang.

## Details

- **Colours:** a file that does not name its colour matrix is BT.601 with limited range (16 to 235). A file that names
  one gets that. `[code]`
- **Transparency** is not used: every picture is opaque. `[own]`
- **Opening** may decode the first picture before it returns, so "opened" also means "there is a picture". A file
  without one good picture cannot be opened. `[own]`
- **A sound output that stops for good:** when it holds samples and has played none of them for one second, or takes none
  that are offered, while the movie is not paused, the clock goes on by timer from where it was. An output that ran dry
  because reading the file was slow does not count: the movie goes on where it was. `[own]`
- **When that output moves again,** the sound of the time that passed is left out, so sound and picture belong together. What
  the output had already taken is heard first. `[own]`
- **A loop whose sound and pictures differ in length:** up to 50 ms nobody hears or sees it. With a larger difference
  the pictures decide, and the sound is cut or filled with silence. `[own]`
- **Decoding that is too slow all the time:** at least two pictures a second are shown. `[own]`
- **An error in the middle of a file** ends it there, like a file that breaks off. An error in the sound gives silence
  for that moment. `[own]`
- **A time that makes no sense:** a picture or sound that comes more than a second after the one before it, and after the
  end of the movie or more than ten minutes later, follows at once. `[own]`
- **Four pictures** means those that the part itself keeps. What FFmpeg keeps inside does not count. `[own]`
- **More than two channels:** the first two are played. `[own]`

## Tests the part brings along

On a fake source and a fake clock, so they run without the game and without waiting: normal play, no sound, a stall of
one second, pause and resume, loop with and without sound, end, close at every stage, a source that breaks off
halfway, a sound output that takes nothing for a while, and the rectangles for wide, narrow and equal shapes.
