# Movie

Plays the game's movies: it opens a file, decodes ahead on a thread of its own, follows the sound, and hands the game
the picture that is due. [BEHAVIOUR.md](BEHAVIOUR.md) says what it must do, [QUESTIONS.md](QUESTIONS.md) what is still
open and which choice the code makes meanwhile.

| Header | What it offers | Library |
|---|---|---|
| [Movie.h](include/septim/movie/Movie.h) | `Movie`: open, facts, is a picture due, take it, pause, resume, end, numbers and problems for the log. `SoundOutput`: what the game fills in | `septim_movie` |
| [Place.h](include/septim/movie/Place.h) | `Place()`: the rectangle on the screen | `septim_movie` |
| [OpenFile.h](include/septim/movie/OpenFile.h) | `OpenFile()`: a file through FFmpeg | `septim_movie_ffmpeg` |
| [Source.h](include/septim/movie/Source.h) | `Source`: where pictures and sound come from, for tests or another decoder | `septim_movie` |

## Use

```cpp
#include "septim/movie/Movie.h"
#include "septim/movie/OpenFile.h"
#include "septim/movie/Place.h"

using namespace septim::movie;

std::string error;
Options options;
options.sound = &sound; // the game's SoundOutput for this movie, or nothing
options.loop = false;
std::unique_ptr<Movie> movie = Movie::Open(OpenFile("Data/Video/OblivionIntro.bik", error), options, error);
if (!movie)
    Log("cannot play this: " + error);

// Each frame of the game:
if (movie->PictureDue())
    Upload(movie->TakePicture()); // BGRA, valid until the next TakePicture
const Facts& facts = movie->GetFacts();
Draw(Place(facts.width, facts.height, windowWidth, windowHeight, Fit::Inside)); // Fit::Fill for a background
if (movie->Finished())
    movie.reset(); // closes it; good at any moment
```

When `OpenFile` fails, `Movie::Open` gives nothing as well and keeps the reason in `error`.

- The first picture is ready when the movie is open. The clock starts when the game takes it.
- `Movie` is for one game thread. Its calls return at once, except opening, which decodes one picture, and closing, which
  waits for the picture being decoded.
- The calls to a `SoundOutput` come from the game thread and from the movie's thread, never two at a time. `Played()` is
  the movie's clock: the finer its steps, the smoother the picture.
- When the output plays nothing for a second although it has samples or is offered some, the movie goes on by timer. When
  it moves again, the sound leads again.
- After the end, `GetNumbers()` and `Problem()` give what belongs in the log.

## Build

`septim_movie` needs nothing else. `septim_movie_ffmpeg` links to FFmpeg 5 or later (avformat, avcodec, swscale, avutil)
as a separate library. CMake looks for it in the usual places and in `CMAKE_PREFIX_PATH`. A project with its own copy can
define the target `septim_ffmpeg` before it adds this folder.

| Option | Default | |
|---|---|---|
| `SEPTIM_MOVIE_FFMPEG` | on | The decoder. Off: only `septim_movie` and its tests |
| `SEPTIM_MOVIE_TOOL` | on, if this is the main project | The tool below |

The decoder's test also needs the `ffmpeg` program, which makes a few tiny movies while the tests run.

## Try files

    septim_play_movie [--loop N] <file>...

plays files without a window, as fast as they decode. For each it prints the size, the frames in the file, the frames
decoded, shown and dropped, and any error.

## Inside

[Playback](src/Playback.h) holds the rules of time. It has no thread, so its tests are the game and the decoding thread
by turns, with a made-up source, sound output and clock, and never wait. [Movie](src/Movie.cpp) gives it its one thread.
[FfmpegSource](src/FfmpegSource.cpp) is the only file that knows FFmpeg. [Colours](src/Colours.cpp) turns the usual kind of
picture (4:2:0) into BGRA with smooth colours; the other kinds go through FFmpeg. In memory are four pictures and at most one
second of decoded sound.
