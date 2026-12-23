// The own time of something that is played: which moment of it belongs to a moment of the game's clock.
#ifndef SEPTIM_ANIMATION_CLOCK_H
#define SEPTIM_ANIMATION_CLOCK_H

namespace septim::animation
{
enum class AtEnd
{
    Stay,
    StartAgain,
    ThereAndBack,
};

// Brings a time between begin and end. Exactly at the end it is the end; past it, a loop goes on from the begin with
// what was left over. Always gives a moment from begin to end, also for a time that is no number.
double Within(double begin, double end, AtEnd atEnd, double time) noexcept;

// For what runs by itself, without a Player: flames, water, flags. The values are those of its controller in the file,
// and `clock` is the game's clock, or for one that counts from its start the time since then.
struct Controller
{
    double begin = 0, end = 0;
    double speed = 1, phase = 0;
    AtEnd atEnd = AtEnd::StartAgain;
    bool backwards = false;
};
// Exactly at the end of a loop it is the begin.
double TimeOf(const Controller& controller, double clock) noexcept;
} // namespace septim::animation

#endif
