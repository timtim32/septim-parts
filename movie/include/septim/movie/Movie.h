// Plays one movie. The game opens a file, asks each frame whether a new picture is due, and draws it.
//
// Every function of Movie is for one game thread and returns at once, except Open and Close: Open decodes the first
// picture, Close waits until the decoding thread is done with the picture it is working on.
#ifndef SEPTIM_MOVIE_MOVIE_H
#define SEPTIM_MOVIE_MOVIE_H

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace septim::movie
{
class Source;

using Time = std::chrono::nanoseconds;

struct Facts
{
    int width = 0;
    int height = 0;
    std::int64_t frames = 0; // pictures in the file, 0 if the file does not say
    int rateNum = 0;         // pictures a second, as a fraction: 2997 / 100
    int rateDen = 1;
    bool sound = false;
    int soundRate = 0;     // samples a second
    int soundChannels = 0; // 1 or 2, as the part gives them
};

struct Picture
{
    const std::uint8_t* pixels = nullptr; // BGRA, 8 bits each, the top row first; always opaque
    int rowBytes = 0;                     // from one row to the next, at least 4 * width
    int width = 0;
    int height = 0;
    Time time{}; // when it is due, counted from the start of the movie and on through every loop
};

// The game's sound device for one movie. The part never makes two calls at the same time, but they come from the game
// thread and from the part's own thread. Each must return at once, and none may call the movie.
// A "frame" is one sample for each channel.
class SoundOutput
{
public:
    virtual ~SoundOutput() = default;

    // The first call, during Movie::Open. False: no sound possible, the movie plays without.
    virtual bool Open(int rate, int channels) = 0;

    // Offers interleaved samples and gives the number of frames taken, which may be fewer or none. They are copied:
    // the memory belongs to the part. Also called while stopped, to have something ready.
    virtual std::size_t Take(const std::int16_t* samples, std::size_t frames) = 0;

    // Frames heard since Open. This is the movie's clock, so it counts only frames that were taken, not the silence of
    // a device that ran dry, and it reaches the number taken once all are played. When it stands still for a second
    // with samples to play, or takes none, the movie goes on by timer until it moves again.
    virtual std::int64_t Played() = 0;

    // Stopped at first. Stop keeps what is not played yet, and Start goes on from there. A device that ran dry goes on
    // by itself when it gets new samples.
    virtual void Start() = 0;
    virtual void Stop() = 0;
};

// The timer for a movie without sound. Tests bring their own.
class Clock
{
public:
    virtual ~Clock() = default;
    virtual Time Now() const = 0;
};

struct Options
{
    bool loop = false;
    SoundOutput* sound = nullptr; // must outlive the movie; without it the movie plays silent
    const Clock* clock = nullptr; // must outlive the movie; without it the computer's steady clock
};

struct Numbers
{
    std::int64_t decoded = 0;
    std::int64_t shown = 0;
    std::int64_t dropped = 0;
    Time largestDelay{}; // of a shown picture, from when it was due until the game took it
    double soundSeconds = 0;
};

class Movie
{
public:
    // Takes a source, such as OpenFile() gives. Without a picture to show there is no movie: the result is empty and
    // `error` says why. Without a source it keeps what is in `error`, so OpenFile() can stand in the same call.
    static std::unique_ptr<Movie> Open(std::unique_ptr<Source> source, const Options& options, std::string& error);

    // Closes the movie. Good at any moment. The sound output is stopped and not used again.
    ~Movie();
    Movie(const Movie&) = delete;
    Movie& operator=(const Movie&) = delete;

    const Facts& GetFacts() const;

    // True for the first picture right after Open, and the clock starts when that one is taken.
    bool PictureDue();

    // Goes on to the picture that is due, if there is one, and gives the current picture. Its pixels stay valid until
    // the next call of TakePicture.
    Picture TakePicture();

    // A second Pause or Resume does nothing. A movie may be paused before its first picture.
    void Pause();
    void Resume();

    // The last picture was shown for its full time and the sound is played out. Never true for a looping movie, unless
    // its file can no longer be read.
    bool Finished();

    Numbers GetNumbers();

    // What went wrong while playing, for the log: a file that breaks off, a sound device that is not there or
    // stood still. Empty if nothing did.
    std::string Problem();

private:
    struct Impl;
    explicit Movie(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};
} // namespace septim::movie

#endif
