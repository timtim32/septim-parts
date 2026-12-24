// What a movie can be. Beyond that a file is damaged.
#ifndef SEPTIM_MOVIE_POSSIBLE_FACTS_H
#define SEPTIM_MOVIE_POSSIBLE_FACTS_H

#include "septim/movie/Movie.h"

namespace septim::movie
{
constexpr int kMaxSide = 8192;

inline bool PossibleFacts(const Facts& f)
{
    return f.width > 0 && f.height > 0 && f.width <= kMaxSide && f.height <= kMaxSide && f.rateNum > 0 &&
           f.rateDen > 0 && f.rateNum / f.rateDen <= 1000 && f.rateDen / f.rateNum <= 10 && f.frames >= 0;
}
constexpr const char* kImpossible = "impossible size or frame rate";

// How long the movie takes by what the file says, or 0 when it does not say.
inline Time LengthByFacts(const Facts& f)
{
    constexpr double kMost = 1e18; // 31 years. A damaged number can say more than a Time can hold.
    const double length = static_cast<double>(f.frames) * 1e9 * f.rateDen / f.rateNum;
    return Time(static_cast<std::int64_t>(length < kMost ? length : kMost));
}
} // namespace septim::movie

#endif
