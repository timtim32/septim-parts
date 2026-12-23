// Where a movie's pictures and sound come from: a file through FFmpeg, or a made-up one in a test.
#ifndef SEPTIM_MOVIE_SOURCE_H
#define SEPTIM_MOVIE_SOURCE_H

#include "septim/movie/Movie.h"

namespace septim::movie
{
enum class Read
{
    Got,    // a picture or samples
    Again,  // nothing yet: call again. It lets a long read be left halfway.
    End,    // the end of the file
    Broken, // the file breaks off here; Problem() says how
};

// Pictures and sound are read apart from each other, each in its own order. After End or Broken the next read of that
// kind starts again at the beginning of the file. One thread at a time uses a source.
class Source
{
public:
    virtual ~Source() = default;

    // Never changes.
    virtual const Facts& GetFacts() const = 0;

    // Nobody will read the sound, so do not keep it. Called before the first read, or not at all.
    virtual void IgnoreSound() = 0;

    // Decodes the next picture. `time` counts from the start of the file.
    virtual Read ReadPicture(Time& time) = 0;

    // Writes the picture read last as opaque BGRA. Also possible after ReadPicture gave End or Broken. `pixels` and
    // `rowBytes` are multiples of 64.
    virtual void CopyPicture(std::uint8_t* pixels, int rowBytes) = 0;

    // Writes at most `room` frames of interleaved samples; `frames` is the number written.
    virtual Read ReadSound(std::int16_t* samples, std::size_t room, std::size_t& frames) = 0;

    // Why the last read gave Broken.
    virtual std::string Problem() const = 0;
};
} // namespace septim::movie

#endif
