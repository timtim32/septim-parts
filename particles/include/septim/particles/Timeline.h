// The moments at which particles are born, worked out once and then shared. See "Birth" in particles/BEHAVIOUR.md.
#ifndef SEPTIM_PARTICLES_TIMELINE_H
#define SEPTIM_PARTICLES_TIMELINE_H

#include "septim/particles/Description.h"

#include <memory>
#include <string>
#include <vector>

namespace septim::particles
{
// Never changes after it is made, so any number of copies on any thread may use one.
class Timeline
{
public:
    // Gives nothing and fills `error` when the numbers make no sense.
    static std::shared_ptr<const Timeline> Make(const Births& births, std::string& error) noexcept;

    double Begin() const { return begin; }
    double End() const { return end; }
    bool Once() const { return once; }
    // True when every round brings particles, for ever.
    bool Repeats() const { return !once && total > 0; }

    // Whole particles born from the begin of a round up to and with this moment, and in a whole round.
    double BornUntil(double moment) const;
    double BornInRound() const { return total; }
    // The moment of particle 1, 2, ... of a round.
    double MomentOf(double number) const;
    // The moment that belongs to any other: a repeating timeline goes round.
    double Wrap(double moment) const;

private:
    // A stretch in which births a second follow one straight line that is never below 0.
    struct Stretch
    {
        double from, length, rate, slope, before; // `before`: how many were born before it, not rounded.
    };
    std::vector<Stretch> stretches; // Only those with births.
    double begin = 0, end = 0, total = 0;

    bool once = false;
};
} // namespace septim::particles

#endif
