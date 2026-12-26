#include "septim/animation/Player.h"

#include "Channels.h"
#include "Remainder.h"
#include "Text.h"
#include "Turns.h"
#include "septim/animation/Clock.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <limits>

namespace septim::animation
{
using namespace detail;

namespace
{
// So close to the end of a change counts as past it, so that rounding does not decide.
constexpr double NEARLY = 0.0001;

// A priority in a file that means: the one given at the start.
constexpr std::uint8_t GIVEN = 255;

AtEnd EndOf(const Animation& a) { return a.Loops() ? AtEnd::StartAgain : AtEnd::Stay; }
double OwnTime(const Animation& a, double time) { return Within(a.Begin(), a.End(), EndOf(a), time); }
bool GoesRound(const Animation& a) { return a.Loops() && a.End() > a.Begin(); }

// Which round of a loop a time is in. From the own time, so that both always agree about the seam.
double RoundOf(const Animation& a, double time, double own)
{
    return GoesRound(a) ? std::nearbyint((time - own) / (a.End() - a.Begin())) : 0;
}

// How many whole rounds of a loop were taken off its own time, when it went `step` while the clock went `clock`. Only a
// step back can hide them; a step ahead is a real one, however long. What is left without those rounds has to be a way
// that fits the clock: a jump back to another place is a real one too.
double RoundsOff(const Animation& a, double step, double clock)
{
    if (!GoesRound(a) || !(step < -NEARLY))
        return 0;
    const double length = a.End() - a.Begin();
    // A clock that leapt, with the offset against it, says nothing.
    const double wanted = clock > 0 && clock < length ? clock : 0;
    const double rounds = std::nearbyint((wanted - step) / length);
    if (!std::isfinite(rounds))
        return 0;
    // The game lets no animation go so much faster than the clock. One that was set back does not say how long it was.
    constexpr double FASTEST = 4;
    const double left = step + rounds * length;
    const bool fits = clock < 0 || (left > -NEARLY && left < FASTEST * clock + NEARLY);
    return fits ? rounds : 0;
}

bool Good(double v) { return std::isfinite(v) && v >= 0; }

// The foot marks of an animation as a scale: the first mark is at 0, the next at 1, and so on over the rounds. Between
// two marks it goes in a straight line.
double MarkTime(const Animation& a, std::size_t mark) { return a.TextKeys()[a.Marks()[mark]].time - a.Begin(); }
double MarksAt(const Animation& a, double time)
{
    const std::size_t count = a.Marks().size();
    const double length = a.End() - a.Begin();
    const double past = (a.Loops() ? time : std::min(time, a.End())) - a.Begin();
    const double round = std::floor(past / length);
    const double x = past - round * length;
    std::size_t after = 0; // How many marks of this round have been passed.
    while (after < count && MarkTime(a, after) <= x)
        ++after;
    const double from = after > 0 ? MarkTime(a, after - 1) : MarkTime(a, count - 1) - length;
    const double to = after < count ? MarkTime(a, after) : MarkTime(a, 0) + length;
    const double share = to > from ? (x - from) / (to - from) : 0;
    return round * static_cast<double>(count) + static_cast<double>(after) - 1 + share;
}
double TimeAtMarks(const Animation& a, double marks)
{
    if (!std::isfinite(marks))
        return a.Begin();
    const std::size_t count = a.Marks().size();
    const double length = a.End() - a.Begin();
    const double whole = std::floor(marks);
    const double round = std::floor(whole / static_cast<double>(count));
    // Kept within the marks before it becomes a whole number: far from 0 the rounding is larger than a round.
    const double left =
        std::min(std::max(whole - round * static_cast<double>(count), 0.0), static_cast<double>(count - 1));
    const std::size_t mark = static_cast<std::size_t>(left);
    const double from = MarkTime(a, mark);
    const double to = mark + 1 < count ? MarkTime(a, mark + 1) : MarkTime(a, 0) + length;
    return a.Begin() + round * length + from + (to - from) * (marks - whole);
}
const std::string& MarkText(const Animation& a, std::size_t mark)
{
    return a.TextKeys()[a.Marks()[mark % a.Marks().size()]].text;
}

// The mark of `to` that is the same as `mark` of `from`: if possible one whose next is the same as well.
std::optional<std::size_t> SameMark(const Animation& from, std::size_t mark, const Animation& to)
{
    std::optional<std::size_t> found;
    for (std::size_t i = 0; i < to.Marks().size(); ++i)
    {
        if (!SameText(MarkText(to, i), MarkText(from, mark)))
            continue;
        if (SameText(MarkText(to, i + 1), MarkText(from, mark + 1)))
            return i;
        if (!found)
            found = i;
    }
    return found;
}

// Turns are added up by share, each with the sign that brings it nearest to the sum so far.
struct TurnSum
{
    Quat sum{0, 0, 0, 0};
    void Add(const Quat& turn, double share) { sum = Mix(sum, 1, turn, Dot(sum, turn) < 0 ? -share : share); }
};
} // namespace

// One of those that count for a bone: an animation, or the frozen pose that it comes from.
struct Player::Part
{
    const Slot* slot = nullptr;
    std::int32_t track = -1;
    bool frozen = false;
    std::uint8_t priority = 0;
    double weight = 0, ease = 0;
    double share = 0;
};

// How the root goes from one moment to another, seen from the direction it has at the first.
struct Player::Way
{
    std::array<double, 3> go{};
    Quat turn;

    Way Then(const Way& next) const
    {
        Way both;
        const std::array<double, 3> turned = Rotate(turn, next.go);
        for (std::size_t i = 0; i < 3; ++i)
            both.go[i] = go[i] + turned[i];
        both.turn = Normalized(turn * next.turn);
        return both;
    }
    Way Back() const
    {
        Way back;
        back.turn = detail::Back(turn);
        back.go = Rotate(back.turn, {-go[0], -go[1], -go[2]});
        return back;
    }
    static std::array<double, 3> Rotate(const Quat& turn, const std::array<double, 3>& v)
    {
        const Quat q = turn * Quat{0, v[0], v[1], v[2]} * detail::Back(turn);
        return {q.x, q.y, q.z};
    }
};

namespace
{
// Chapter 6.2: the highest priority counts first, and what it leaves goes to the next one. When the parts so far have
// no share at all, because they are only about to begin, the ones below them count as if they were alone.
template <typename Part> void ShareOut(Part* parts, std::size_t count)
{
    int below = 256; // The parts of this priority and above have been looked at.
    for (;;)
    {
        int highest = -1, next = -1;
        std::size_t left = 0, high = 0;
        for (std::size_t i = 0; i < count; ++i)
        {
            const int priority = parts[i].priority;
            if (priority >= below)
                continue;
            ++left;
            if (priority > highest)
            {
                next = highest;
                highest = priority;
                high = parts[i].frozen ? 0 : 1; // A frozen pose and its animation are one together.
            }
            else if (priority == highest)
                high += parts[i].frozen ? 0 : 1;
            else
                next = std::max(next, priority);
        }
        if (left == 0)
            break;
        double most = 0;
        for (std::size_t i = 0; i < count; ++i)
            if (parts[i].priority == highest)
                most = std::max(most, parts[i].ease);
        double sum = 0;
        for (std::size_t i = 0; i < count; ++i)
        {
            Part& part = parts[i];
            const double counts = part.priority == highest ? most : part.priority == next && high == 1 ? 1 - most : 0;
            part.share = left == 1 && part.priority == highest ? 1 : counts * part.weight * part.ease;
            sum += part.share;
        }
        if (sum > 1e-12)
        {
            for (std::size_t i = 0; i < count; ++i)
                parts[i].share /= sum;
            return;
        }
        below = highest;
    }
    // Nothing has any weight. The first is as good as any.
    for (std::size_t i = 0; i < count; ++i)
        parts[i].share = i == 0 ? 1 : 0;
}
} // namespace

namespace
{
// Whether it still counts when every change is over.
bool Stays(State state) { return state == State::On || state == State::FadingIn || state == State::ChangingTo; }

std::uint32_t BitOf(std::size_t slot) { return std::uint32_t{1} << slot; }

struct TrackOfBone
{
    std::size_t bone;
    template <typename Slot> std::int32_t operator()(const Slot& slot) const
    {
        return bone < slot.binding->trackOfBone.size() ? slot.binding->trackOfBone[bone] : -1;
    }
};
} // namespace

Player::Slot* Player::Find(Id id) noexcept
{
    return id < m_slots.size() && m_slots[id].binding ? &m_slots[id] : nullptr;
}
const Player::Slot* Player::Find(Id id) const noexcept
{
    return id < m_slots.size() && m_slots[id].binding ? &m_slots[id] : nullptr;
}

Id Player::Add(std::shared_ptr<const Binding> binding) noexcept
{
    if (!binding || !binding->animation)
        return NOBODY;
    try
    {
        const auto free =
            std::find_if(m_slots.begin(), m_slots.end(), [](const Slot& slot) { return slot.binding == nullptr; });
        const std::size_t id = static_cast<std::size_t>(free - m_slots.begin());
        if (id >= MOST)
            return NOBODY;
        Slot slot;
        const Animation& a = *binding->animation;
        for (std::size_t i = 0; i < a.TrackCount(); ++i)
            if (a.m_tracks[i].missesNothing)
                slot.memories.push_back({static_cast<std::uint32_t>(i), {}});
        slot.binding = std::move(binding);
        if (free == m_slots.end())
            m_slots.push_back(std::move(slot));
        else
            *free = std::move(slot);
        return static_cast<Id>(id);
    }
    catch (const std::exception&)
    {
        return NOBODY;
    }
}

void Player::Remove(Id id) noexcept
{
    if (Slot* slot = Find(id))
    {
        BeforeChange(id, 0);
        *slot = Slot();
    }
}

bool Player::Rebind(Id id, std::shared_ptr<const Binding> binding) noexcept
{
    Slot* slot = Find(id);
    if (!slot || !binding || binding->animation != slot->binding->animation)
        return false;
    if (!slot->frozen.empty())
    {
        // The frozen pose goes along to the new numbers of the bones. A track tells which bone is which.
        const std::vector<std::int32_t>&before = slot->binding->trackOfBone, &now = binding->trackOfBone;
        std::vector<Pose> frozen;
        try
        {
            frozen.resize(now.size());
        }
        catch (const std::exception&)
        {
            return false;
        }
        for (std::size_t bone = 0; bone < now.size(); ++bone)
        {
            const auto same = std::find(before.begin(), before.end(), now[bone]);
            const std::size_t old = static_cast<std::size_t>(same - before.begin());
            if (now[bone] >= 0 && old < std::min(before.size(), slot->frozen.size()))
                frozen[bone] = slot->frozen[old];
        }
        slot->frozen = std::move(frozen);
    }
    Renumber(slot->binding->trackOfBone, binding->trackOfBone);
    slot->binding = std::move(binding);
    return true;
}

// From what is playing to how much it counts.
void Player::Weigh(Slot& slot) noexcept
{
    const Playing& p = slot.playing;
    double done = p.counting ? 1 : 0;
    if (p.length > 0)
        done = std::min(p.passed / p.length, 1.0);
    const double in = p.from + (1 - p.from) * done, out = p.from * (1 - done);
    slot.weight = p.weight;
    slot.ease = 1;
    switch (p.state)
    {
    case State::Off:
        slot.weight = slot.ease = 0;
        break;
    case State::On:
        break;
    case State::FadingIn:
        slot.ease = in;
        break;
    case State::FadingOut:
        slot.ease = out;
        if (p.standsAt) // It keeps its part of the mix with the frozen pose, and the two fade out together.
        {
            slot.weight *= p.from;
            slot.ease = 1 - done;
        }
        break;
    case State::ChangingTo:
        slot.weight *= in;
        break;
    case State::ChangingFrom:
        slot.weight *= out;
        break;
    }
}

namespace
{
// How far in an animation is, from 0 to 1, whatever sort of change brought it there.
float FarIn(const Playing& p, double weight, double ease)
{
    switch (p.state)
    {
    case State::Off:
        return 0;
    case State::ChangingTo:
    case State::ChangingFrom:
        return p.weight > 0 ? static_cast<float>(std::min(weight / p.weight, 1.0)) : 0.0f;
    case State::FadingOut:
        return static_cast<float>(p.standsAt ? p.from * ease : ease);
    default:
        return static_cast<float>(ease);
    }
}

void Begin(Playing& p, State state, double length, float from)
{
    p.state = state;
    p.length = length;
    p.passed = 0;
    p.counting = false;
    p.from = from;
    p.standsAt.reset();
    p.follows = NOBODY;
    p.marksAhead = 0;
}
} // namespace

bool Player::Start(Id id, const StartSettings& settings) noexcept
{
    Slot* slot = Find(id);
    if (!slot || !Good(settings.weight) || !Good(settings.length))
        return false;
    BeforeChange(id, settings.length);
    Playing& p = slot->playing;
    const float from = FarIn(p, slot->weight, slot->ease);
    Begin(p, settings.length > 0 ? State::FadingIn : State::On, settings.length, from);
    p.weight = settings.weight;
    p.priority = settings.priority;
    p.afresh = settings.afresh || !p.time;
    p.fromOffset = false;
    slot->frozen.clear();
    slot->waits = true;
    Weigh(*slot);
    return true;
}

bool Player::Stop(Id id, double length) noexcept
{
    Slot* slot = Find(id);
    if (!slot || !Good(length))
        return false;
    Playing& p = slot->playing;
    if (p.state == State::Off)
        return true;
    BeforeChange(id, length);
    const bool atOnce = length == 0 || slot->waits;
    if (!atOnce && p.standsAt)
    {
        // It has not begun to run, and does not do so any more: it fades out standing still, with its frozen pose.
        const std::optional<double> stands = p.standsAt;
        const bool fades = p.state == State::FadingOut;
        const double left = fades ? slot->ease : 1;
        const float from = fades ? p.from : FarIn(p, slot->weight, slot->ease);
        Begin(p, State::FadingOut, left > 0 ? length / left : length, from);
        p.standsAt = stands;
        p.passed = p.length - length; // As far as it had faded already.
        Weigh(*slot);
        return true;
    }
    Begin(p, atOnce ? State::Off : State::FadingOut, atOnce ? 0 : length, FarIn(p, slot->weight, slot->ease));
    slot->frozen.clear();
    if (atOnce)
        slot->runs = slot->waits = p.fromOffset = false;
    Weigh(*slot);
    return true;
}

bool Player::CrossFade(Id from, Id to, const StartSettings& settings) noexcept
{
    if (from == to || !Find(from) || !Find(to) || !Good(settings.weight) || !Good(settings.length))
        return false;
    return Stop(from, settings.length) && Start(to, settings);
}

bool Player::CanMatch(Id from, Id to) const noexcept
{
    const Slot *one = Find(from), *other = Find(to);
    if (!one || !other || from == to)
        return false;
    const Animation &a = *one->binding->animation, &b = *other->binding->animation;
    if (a.Marks().empty() || b.Marks().empty() || !(a.End() > a.Begin()) || !(b.End() > b.Begin()) ||
        a.TrackCount() != b.TrackCount())
        return false;
    // The first letter behind `m:`.
    const std::string &textA = MarkText(a, 0), &textB = MarkText(b, 0);
    if (!SameText(textA.substr(0, 3), textB.substr(0, 3)))
        return false;
    for (std::size_t i = 0; i < a.Marks().size(); ++i)
        if (!SameMark(a, i, b))
            return false;
    return true;
}

bool Player::MatchedChange(Id from, Id to, const StartSettings& settings) noexcept
{
    if (!CanMatch(from, to) || !Good(settings.weight) || !Good(settings.length) || !(settings.length > 0))
        return false;
    Slot &old = *Find(from), &fresh = *Find(to);
    if (old.playing.state == State::Off)
        return false;
    BeforeChange(from, settings.length);
    BeforeChange(to, settings.length);
    Begin(old.playing, State::ChangingFrom, settings.length, FarIn(old.playing, old.weight, old.ease));
    old.playing.follows = to;
    old.frozen.clear();
    Weigh(old);

    Begin(fresh.playing, State::ChangingTo, settings.length, 0);
    fresh.playing.weight = settings.weight;
    fresh.playing.priority = settings.priority;
    fresh.playing.afresh = true;
    fresh.playing.fromOffset = false;
    fresh.frozen.clear();
    fresh.waits = true;
    Weigh(fresh);
    return true;
}

bool Player::ChangeFromPose(Id to, const Pose* now, std::size_t bones, const StartSettings& settings,
                            std::optional<double> standsAt) noexcept
{
    Slot* slot = Find(to);
    if (!slot || (!now && bones > 0) || !Good(settings.weight) || !Good(settings.length) ||
        (standsAt && !std::isfinite(*standsAt)))
        return false;
    try
    {
        // First, because it is the only thing that can fail.
        std::vector<Pose> frozen(now, now + bones);
        for (Pose& pose : frozen)
        {
            pose.hasPlace = pose.hasPlace && std::isfinite(pose.place.x) && std::isfinite(pose.place.y) &&
                            std::isfinite(pose.place.z);
            pose.hasSize = pose.hasSize && std::isfinite(pose.size);
            pose.turn = ToTurn(Normalized(ToQuat(pose.turn)));
        }
        BeforeChange(to, settings.length);
        Begin(slot->playing, State::ChangingTo, settings.length, 0);
        slot->frozen = std::move(frozen);
    }
    catch (const std::exception&)
    {
        return false;
    }
    const Animation& a = *slot->binding->animation;
    slot->playing.weight = settings.weight;
    slot->playing.priority = settings.priority;
    slot->playing.afresh = true;
    slot->playing.fromOffset = false;
    slot->playing.standsAt = Within(a.Begin(), a.End(), AtEnd::Stay, standsAt.value_or(a.Begin()));
    slot->waits = true;
    Weigh(*slot);
    return true;
}

// What lies between the step before and this one, for one that ran at both. `passed` is what the clock went.
void Player::LookBack(Slot& slot, double passed) noexcept
{
    const Animation& a = *slot.binding->animation;
    const std::optional<double>& set = slot.playing.time;
    slot.moved = true;
    if (!slot.wasSet || !set)
    {
        slot.roundsOff = RoundsOff(a, slot.time - slot.timeBefore, passed * a.Speed());
        return;
    }
    // The latest moment before now at which it was at the time that was set.
    double back = OwnTime(a, slot.time) - *set;
    if (GoesRound(a) && back < 0)
        back += a.End() - a.Begin();
    // Nearly a whole round is no way at all, in the rounding of what was saved.
    if (GoesRound(a) && a.End() - a.Begin() - back < 0.001)
        back = 0;
    slot.timeBefore = GoesRound(a) ? slot.time - back : *set;
}

// One animation by itself, one step on.
void Player::Advance(Slot& slot, double clock, double passed) noexcept
{
    Playing& p = slot.playing;
    const Animation& a = *slot.binding->animation;
    slot.weightBefore = slot.weight;
    slot.easeBefore = slot.ease;
    slot.timeBefore = slot.time;
    slot.roundsOff = 0;
    slot.began = slot.moved = slot.waits = slot.leaves = false;
    if (p.state == State::Off)
        return;

    if (p.state != State::On)
    {
        p.passed += p.counting ? std::max(passed, 0.0) : 0;
        p.counting = true;
        if (p.passed >= p.length - NEARLY)
        {
            const double beyond = std::max(p.passed - p.length, 0.0); // How long ago that was.
            if (p.state == State::FadingOut || p.state == State::ChangingFrom)
            {
                // It still goes on to the moment the change was over, for the root and the text keys. Its own time as
                // others see it stays that of the last step at which it was there.
                Weigh(slot);
                slot.leaves = true;
                slot.beyond = beyond;
                if (const double time = (clock - beyond + p.offset) * a.Speed(); !p.standsAt && std::isfinite(time))
                    slot.time = time;
                if (slot.runs)
                    LookBack(slot, passed < 0 ? passed : std::max(passed - beyond, 0.0));
                slot.wasSet = false;
                return;
            }
            const std::optional<double> stood = p.standsAt;
            Begin(p, State::On, 0, 1);
            slot.frozen.clear();
            if (stood) // It runs from the moment the change was over.
                p.offset = (*stood / a.Speed()) + beyond - clock;
        }
    }
    Weigh(slot);

    const auto runFrom = [&](double time)
    {
        slot.time = time;
        p.offset = time / a.Speed() - clock;
    };
    const bool fromOffset = p.fromOffset && !p.standsAt;
    const bool goesOn = slot.runs && !fromOffset && !p.afresh;
    const double byClock = (clock + p.offset) * a.Speed();
    if (fromOffset && std::isfinite(byClock))
        slot.time = byClock;
    else if (p.afresh)
    {
        runFrom(p.standsAt.value_or(a.Begin()));
        slot.began = true;
    }
    else if (p.standsAt)
        runFrom(*p.standsAt);
    else if (!slot.runs)
        runFrom(p.time.value_or(a.Begin()));
    else if (std::isfinite(byClock))
        slot.time = byClock;

    if (goesOn)
        LookBack(slot, passed);
    slot.wasSet = false;
    slot.runs = true;
    p.afresh = p.fromOffset = false;
    p.time = OwnTime(a, slot.time);
}

// After both have advanced: at the first step the new one is put where the old one is, and from then on the old one
// goes where the new one is.
void Player::Follow(Slot& follower, double clock) noexcept
{
    Playing& p = follower.playing;
    Slot* leader = Find(p.follows);
    // Both have their last step together: then the new one is already on.
    if (!leader || leader == &follower || (leader->playing.state != State::ChangingTo && !follower.leaves))
    {
        p.follows = NOBODY;
        return;
    }
    const Animation &a = *follower.binding->animation, &b = *leader->binding->animation;
    if (a.Marks().empty() || b.Marks().empty() || GoesRound(a) != GoesRound(b) || !(a.End() > a.Begin()) ||
        !(b.End() > b.Begin()))
    {
        p.follows = NOBODY;
        return;
    }
    const auto put = [clock](Slot& slot, const Animation& animation, double time)
    {
        slot.time = time;
        slot.playing.offset = time / animation.Speed() - clock;
        slot.playing.time = OwnTime(animation, time);
    };
    if (leader->began)
    {
        const double marks = MarksAt(a, OwnTime(a, follower.time));
        const double count = static_cast<double>(a.Marks().size());
        const double whole = std::floor(marks);
        const std::size_t mark = static_cast<std::size_t>(whole < 0 ? whole + count : whole) % a.Marks().size();
        const double same = static_cast<double>(SameMark(a, mark, b).value_or(0)) + (marks - whole);
        put(*leader, b, TimeAtMarks(b, same));
        p.marksAhead = MarksAt(a, follower.time) - same;
        if (!std::isfinite(p.marksAhead)) // An own time beyond all reason.
            p.follows = NOBODY;
        return;
    }
    // Its own time comes from the marks of the other from here on, and runs on where rounds were taken off that one.
    p.marksAhead += leader->roundsOff * static_cast<double>(b.Marks().size());
    follower.roundsOff = 0;
    if (follower.leaves)
        follower.time = TimeAtMarks(a, MarksAt(b, leader->time - follower.beyond * b.Speed()) + p.marksAhead);
    else
        put(follower, a, TimeAtMarks(a, MarksAt(b, leader->time) + p.marksAhead));
}

Player::Way Player::WayOf(const Slot& slot) noexcept
{
    const Animation& a = *slot.binding->animation;
    const std::size_t track = *a.RootTrack();
    const Quat first = ToQuat(a.PoseAt(track, a.Begin()).turn);
    const auto between = [&](double from, double to)
    {
        const Pose one = a.PoseAt(track, from), other = a.PoseAt(track, to);
        const Quat back = detail::Back(Normalized(ToQuat(one.turn) * detail::Back(first)));
        Way way;
        way.go = Way::Rotate(back, {static_cast<double>(other.place.x) - one.place.x,
                                    static_cast<double>(other.place.y) - one.place.y,
                                    static_cast<double>(other.place.z) - one.place.z});
        way.turn = Normalized(back * ToQuat(other.turn) * detail::Back(first));
        return way;
    };
    double from = OwnTime(a, slot.timeBefore), to = OwnTime(a, slot.time);
    double rounds = RoundOf(a, slot.time, to) - RoundOf(a, slot.timeBefore, from) + slot.roundsOff;
    if (rounds == 0 || !std::isfinite(rounds)) // Not finite: an own time beyond all reason.
        return between(from, to);
    const bool backwards = rounds < 0;
    if (backwards)
    {
        std::swap(from, to);
        rounds = -rounds;
    }
    Way way = between(from, a.End());
    // Whole rounds in between, by doubling: also for a step of many years.
    Way whole = between(a.Begin(), a.End());
    for (std::uint32_t left = static_cast<std::uint32_t>(std::min(rounds - 1, 1e9)); left > 0; left /= 2)
    {
        if (left % 2 == 1)
            way = way.Then(whole);
        whole = whole.Then(whole);
    }
    way = way.Then(between(a.Begin(), to));
    return backwards ? way.Back() : way;
}

// Everyone who has a track for something. For the way of the root only those that came from somewhere in the last step,
// as one that joins starts to count its way at that step and does not hold up the others.
template <Player::Asks ASKS, typename TrackOf>
std::size_t Player::Collect(Part* parts, TrackOf trackOf, [[maybe_unused]] std::size_t bone,
                            Heights& heights) const noexcept
{
    std::size_t count = 0;
    for (const Slot& slot : m_slots)
    {
        if (!slot.binding || slot.playing.state == State::Off)
            continue;
        if constexpr (ASKS == Asks::Way)
            if (!slot.moved)
                continue;
        if constexpr (ASKS == Asks::Aim)
            if (!Stays(slot.playing.state))
                continue;
        const std::int32_t track = trackOf(slot);
        if (track < 0)
            continue;
        Part part;
        part.slot = &slot;
        part.track = track;
        part.priority = slot.binding->animation->PriorityOf(static_cast<std::size_t>(track));
        if (part.priority == GIVEN)
            part.priority = slot.playing.priority;
        if (slot.waits)
        {
            heights.waits = std::max(heights.waits, static_cast<int>(part.priority));
            continue;
        }
        heights.counts = std::max(heights.counts, static_cast<int>(part.priority));
        if constexpr (ASKS == Asks::Aim)
        {
            part.weight = slot.playing.weight;
            part.ease = 1;
            parts[count++] = part;
        }
        else
        {
            part.weight = slot.weight;
            part.ease = slot.ease;
            parts[count++] = part;
            if (bone < slot.frozen.size())
            {
                part.frozen = true;
                part.weight = slot.playing.weight - slot.weight;
                parts[count++] = part;
            }
        }
    }
    return count;
}

template <Player::Asks ASKS, typename TrackOf>
std::size_t Player::Gather(Part* parts, TrackOf trackOf, std::size_t bone) const noexcept
{
    Heights heights;
    const std::size_t count = Collect<ASKS>(parts, trackOf, bone, heights);
    if (heights.waits >= heights.counts)
        return 0; // The one that counts most has not begun: leave the bone as it is.
    ShareOut(parts, count);
    return count;
}

void Player::MoveRoot() noexcept
{
    std::array<Part, 2 * MOST> parts;
    const auto root = [](const Slot& slot)
    {
        const std::optional<std::size_t> track = slot.binding->animation->RootTrack();
        return track ? static_cast<std::int32_t>(*track) : -1;
    };
    // The frozen pose does not go anywhere, but holds the others up by its share.
    const std::size_t count = Gather<Asks::Way>(parts.data(), root, 0);
    if (count == 0)
        return;
    std::array<double, 2 * MOST> shares{};
    for (std::size_t i = 0; i < count; ++i)
    {
        Part& part = parts[i];
        shares[i] = part.share;
        part.weight = part.frozen ? part.slot->playing.weight - part.slot->weightBefore : part.slot->weightBefore;
        part.ease = part.slot->easeBefore;
        part.share = 0;
    }
    // During a change the shares move while the step lasts, so take the middle of both ends. With one end alone the way
    // would depend on the number of pictures a second.
    ShareOut(parts.data(), count);
    Way step;
    TurnSum turn;
    for (std::size_t i = 0; i < count; ++i)
    {
        const double share = (shares[i] + parts[i].share) / 2;
        if (share == 0)
            continue;
        const Way way = parts[i].frozen ? Way() : WayOf(*parts[i].slot);
        for (std::size_t axis = 0; axis < 3; ++axis)
            step.go[axis] += way.go[axis] * share;
        turn.Add(way.turn, share);
    }
    step.turn = Normalized(turn.sum);

    Way all;
    all.go = {m_root.x, m_root.y, m_root.z};
    all.turn = Normalized(ToQuat(m_root.turn));
    all = all.Then(step);
    m_root = {all.go[0], all.go[1], all.go[2], ToTurn(all.turn)};
}

void Player::Step(double clock) noexcept
{
    if (!std::isfinite(clock))
        return;
    const double passed = m_hasClock ? clock - m_clock : 0; // Below 0 when the game set its clock back.
    m_clock = clock;
    m_hasClock = true;
    for (Slot& slot : m_slots)
        if (slot.binding)
            Advance(slot, clock, passed);
    for (Slot& slot : m_slots)
        if (slot.binding && slot.playing.follows != NOBODY)
            Follow(slot, clock);
    MoveRoot();
    if (m_soft > 0)
        KeepPace(passed);
    for (Slot& slot : m_slots)
        if (slot.binding && slot.leaves)
        {
            Begin(slot.playing, State::Off, 0, 0);
            slot.frozen.clear();
            slot.runs = false;
            Weigh(slot);
        }
}

void Player::ShiftClock(double by) noexcept
{
    if (!std::isfinite(by) || !std::isfinite(m_clock + by))
        return;
    m_clock += by;
    if (m_shownAt)
        *m_shownAt += by;
    for (Slot& slot : m_slots)
        slot.playing.offset -= by;
}

RootMotion Player::TakeRoot() noexcept
{
    const RootMotion taken = m_root;
    m_root = {};
    return taken;
}

// The pose of one bone by shares. `poseOf` gives what one of them says by itself.
template <typename PoseOf> void Player::MixAll(Pose& to, const Part* parts, std::size_t count, PoseOf poseOf) noexcept
{
    to = {};
    std::array<double, 3> place{};
    TurnSum turn;
    double size = 0, sharePlace = 0, shareSize = 0;
    for (std::size_t i = 0; i < count; ++i)
    {
        const Part& part = parts[i];
        if (part.share == 0)
            continue;
        Pose pose = poseOf(part, i);
        if (part.slot->binding->animation->RootTrack() == static_cast<std::size_t>(part.track))
            pose.hasPlace = pose.hasTurn = false;
        if (part.share == 1)
        {
            to = pose;
            return;
        }
        if (pose.hasPlace)
        {
            place[0] += pose.place.x * part.share;
            place[1] += pose.place.y * part.share;
            place[2] += pose.place.z * part.share;
            sharePlace += part.share;
            to.hasPlace = true;
        }
        if (pose.hasTurn)
        {
            turn.Add(Normalized(ToQuat(pose.turn)), part.share);
            to.hasTurn = true;
        }
        if (pose.hasSize)
        {
            size += pose.size * part.share;
            shareSize += part.share;
            to.hasSize = true;
        }
    }
    if (sharePlace > 0)
        to.place = {ToFloat(place[0] / sharePlace), ToFloat(place[1] / sharePlace), ToFloat(place[2] / sharePlace)};
    if (Dot(turn.sum, turn.sum) > 0)
        to.turn = ToTurn(Normalized(turn.sum));
    if (shareSize > 0)
        to.size = ToFloat(size / shareSize);
}

// At the own times of the last step or at other ones.
void Player::Mix(Pose& to, const Part* parts, std::size_t count, std::size_t bone, SplineWeights* weights,
                 const Moments* moments) const noexcept
{
    MixAll(to, parts, count,
           [&](const Part& part, std::size_t)
           {
               const std::size_t at = static_cast<std::size_t>(part.slot - m_slots.data());
               return part.frozen
                          ? part.slot->frozen[bone]
                          : part.slot->binding->animation->PoseWith(static_cast<std::size_t>(part.track),
                                                                    moments ? (*moments)[at] : *part.slot->playing.time,
                                                                    weights[at]);
           });
}

void Player::PosesWith(const Player& other, const std::int32_t* inOther, Pose* bones, std::size_t count) const noexcept
{
    std::array<Part, 4 * MOST> parts;
    std::array<SplineWeights, 2 * MOST> weights;
    for (std::size_t bone = 0; bone < count; ++bone)
    {
        const auto collect = [&parts](const Player& from, std::size_t first, std::size_t number, Heights& heights)
        {
            Part* to = parts.data() + first;
            return from.m_soft > 0 ? from.Collect<Asks::Aim>(to, TrackOfBone{number}, number, heights)
                                   : from.Collect<Asks::Now>(to, TrackOfBone{number}, number, heights);
        };
        const std::int64_t there = inOther ? inOther[bone] : static_cast<std::int64_t>(bone);
        Heights heights;
        const std::size_t own = collect(*this, 0, bone, heights);
        std::size_t all = own;
        if (there >= 0)
            all += collect(other, own, static_cast<std::size_t>(there), heights);
        if (heights.waits >= heights.counts)
            all = 0;
        ShareOut(parts.data(), all);
        MixAll(bones[bone], parts.data(), all,
               [&](const Part& part, std::size_t i)
               {
                   const bool isOwn = i < own;
                   if (part.frozen)
                       return part.slot->frozen[isOwn ? bone : static_cast<std::size_t>(there)];
                   const std::vector<Slot>& slots = isOwn ? m_slots : other.m_slots;
                   const std::size_t at = static_cast<std::size_t>(part.slot - slots.data()) + (isOwn ? 0 : MOST);
                   return part.slot->binding->animation->PoseWith(static_cast<std::size_t>(part.track),
                                                                  *part.slot->playing.time, weights[at]);
               });
    }
}

void Player::Poses(Pose* bones, std::size_t count) const noexcept
{
    std::array<Part, 2 * MOST> parts;
    std::array<SplineWeights, MOST> weights;
    for (std::size_t bone = 0; bone < count; ++bone)
    {
        const std::size_t all = m_soft > 0 ? Gather<Asks::Aim>(parts.data(), TrackOfBone{bone}, bone)
                                           : Gather<Asks::Now>(parts.data(), TrackOfBone{bone}, bone);
        Mix(bones[bone], parts.data(), all, bone, weights.data());
    }
}

bool Player::SetSoftChanges(double factor) noexcept
{
    if (factor != 0 && !(factor >= 1 && factor <= 3))
        return false;
    m_soft = factor;
    if (factor == 0)
    {
        m_shown.clear();
        m_renumbered.clear();
        m_shownAt.reset();
    }
    return true;
}

namespace
{
// So long after it was last shown, a character comes back as it should be.
constexpr double FORGOTTEN = 0.1;

template <typename Part, typename Slot> std::uint32_t BitsOf(const Part* parts, std::size_t count, const Slot* first)
{
    std::uint32_t bits = 0;
    for (std::size_t i = 0; i < count; ++i)
        if (parts[i].share > 0)
            bits |= BitOf(static_cast<std::size_t>(parts[i].slot - first));
    return bits;
}

std::array<float, 7> ToFloats(const Step7& step)
{
    std::array<float, 7> floats{};
    std::transform(step.begin(), step.end(), floats.begin(), ToFloat);
    return floats;
}
Step7 ToStep(const std::array<float, 7>& floats)
{
    Step7 step{};
    std::copy(floats.begin(), floats.end(), step.begin());
    return step;
}

// What the second one says, and what only the first one says.
Pose Over(Pose pose, const Pose& other)
{
    if (other.hasPlace)
        pose.place = other.place;
    if (other.hasTurn)
        pose.turn = other.turn;
    if (other.hasSize)
        pose.size = other.size;
    pose.hasPlace = pose.hasPlace || other.hasPlace;
    pose.hasTurn = pose.hasTurn || other.hasTurn;
    pose.hasSize = pose.hasSize || other.hasSize;
    return pose;
}
} // namespace

// How fast each own time goes, after a step in which the clock went `passed`.
void Player::KeepPace(double passed) noexcept
{
    constexpr double FASTEST = 4;
    for (Slot& slot : m_slots)
    {
        if (!slot.binding)
            continue;
        const Animation& a = *slot.binding->animation;
        if (!slot.moved)
            slot.pace = a.Speed();
        else if (passed > 1e-6)
        {
            const double went = slot.time - slot.timeBefore + slot.roundsOff * (a.End() - a.Begin());
            if (went >= 0 && went <= FASTEST * a.Speed() * passed) // Otherwise it was put elsewhere.
                slot.pace = went / passed;
        }
    }
}

// Two own times for each, SPEED_OVER apart, to see how fast the bones go: ahead of now or back from it. Never over the
// seam of a loop, where the pose may jump.
void Player::Around(bool ahead, Moments& early, Moments& late) const noexcept
{
    for (std::size_t i = 0; i < m_slots.size(); ++i)
    {
        const Slot& slot = m_slots[i];
        early[i] = late[i] = slot.playing.time.value_or(0);
        if (!slot.binding || !slot.playing.time || slot.playing.standsAt)
            continue;
        const Animation& a = *slot.binding->animation;
        const double at = GoesRound(a) ? *slot.playing.time : slot.time, way = slot.pace * SPEED_OVER;
        const bool goesAhead = ahead ? !GoesRound(a) || at + way <= a.End() : at - way < a.Begin();
        early[i] = Within(a.Begin(), a.End(), AtEnd::Stay, goesAhead ? at : at - way);
        late[i] = Within(a.Begin(), a.End(), AtEnd::Stay, goesAhead ? at + way : at);
    }
}

// How many seconds from the last step to the next `Hit`; 0 when it was passed in that step.
double Player::UntilHit(const Slot& slot) const noexcept
{
    double until = std::numeric_limits<double>::infinity();
    if (!slot.binding || !slot.playing.time || slot.waits)
        return until;
    const Animation& a = *slot.binding->animation;
    const Playing& p = slot.playing;
    for (std::optional<std::size_t> key = a.FindText("Hit"); key; key = a.FindText("Hit", *key + 1))
    {
        const double hit = a.TextKeys()[*key].time;
        double way = hit - (GoesRound(a) ? *p.time : slot.time);
        const double stepped = slot.moved ? slot.time - slot.timeBefore : 0;
        if (way <= 0 && -way <= stepped && (way == 0 || -way < stepped))
            return 0;
        if (way < 0 && GoesRound(a))
            way += a.End() - a.Begin();
        if (way < 0)
            continue;
        if (p.standsAt)
            until = std::min(until, std::max(p.length - p.passed, 0.0) + way / a.Speed());
        else if (slot.pace > 0)
            until = std::min(until, way / slot.pace);
    }
    return until;
}

// The longest that a fade or change goes on for a bone, seen from `since` seconds before the last step. Everything with
// a track for it counts, also what another one with a higher priority lies over.
double Player::StillFades(std::size_t bone, double since) const noexcept
{
    double longest = 0;
    for (const Slot& slot : m_slots)
    {
        const Playing& p = slot.playing;
        if (slot.binding && p.state != State::Off && p.state != State::On && TrackOfBone{bone}(slot) >= 0)
            longest = std::max(longest, std::min(p.length - p.passed + since, p.length));
    }
    return longest;
}

bool Player::IsFresh() const noexcept { return m_shownAt && m_clock - *m_shownAt <= FORGOTTEN + NEARLY; }

// Before an animation is started, stopped or changed: how fast do the bones go that this may change?
void Player::BeforeChange(Id id, double length) noexcept
{
    if (!(m_soft > 0))
        return;
    const std::uint32_t bit = BitOf(id);
    m_changed |= bit;
    m_lengths[id] = length; // The last one counts: it took the place of those before it.
    if (!IsFresh())
        return;
    std::array<Part, 2 * MOST> parts;
    std::array<SplineWeights, MOST> weightsEarly, weightsLate;
    Moments early{}, late{};
    Around(false, early, late);
    for (std::size_t i = 0; i < m_shown.size(); ++i)
    {
        Shown& bone = m_shown[i];
        const Remainder& left = bone.remainder;
        const bool isStill = bone.aims == 0 && !(left.length > 0);
        if (bone.hasSpeed || isStill || ((bone.aims & bit) == 0 && TrackOfBone{i}(m_slots[id]) < 0))
            continue;
        Pose before = bone.rest, now = bone.rest;
        if (bone.aims != 0)
        {
            const std::size_t all = Gather<Asks::Aim>(parts.data(), TrackOfBone{i}, i);
            Mix(before, parts.data(), all, i, weightsEarly.data(), &early);
            Mix(now, parts.data(), all, i, weightsLate.data(), &late);
        }
        bone.speed = ToFloats(StepTo(Moved(before, StepAt(left, static_cast<double>(left.passed) - SPEED_OVER)),
                                     Moved(now, StepAt(left, left.passed))));
        bone.hasSpeed = true;
    }
}

// The bones have other numbers from now on. A track tells which bone is which. Every animation that is bound again
// adds the bones it knows.
void Player::Renumber(const std::vector<std::int32_t>& before, const std::vector<std::int32_t>& now) noexcept
{
    bool same = true;
    for (std::size_t bone = 0; bone < std::min(before.size(), now.size()); ++bone)
        same = same && (before[bone] == now[bone] || before[bone] < 0 || now[bone] < 0);
    if (m_shown.empty() || (same && m_renumbered.empty()))
        return;
    try
    {
        if (m_renumbered.size() < now.size())
            m_renumbered.resize(now.size());
    }
    catch (const std::exception&)
    {
        m_shown.clear();
        m_renumbered.clear();
        m_shownAt.reset();
        return;
    }
    for (std::size_t bone = 0; bone < now.size(); ++bone)
    {
        const std::size_t old =
            static_cast<std::size_t>(std::find(before.begin(), before.end(), now[bone]) - before.begin());
        if (now[bone] >= 0 && old < std::min(before.size(), m_shown.size()))
            m_renumbered[bone] = m_shown[old];
    }
}

void Player::ShownPoses(Pose* bones, std::size_t count) noexcept
{
    if (!m_renumbered.empty())
    {
        m_shown.swap(m_renumbered);
        m_renumbered.clear();
    }
    try
    {
        if (m_soft > 0)
            m_shown.resize(count);
    }
    catch (const std::exception&)
    {
        m_shownAt.reset();
    }
    if (!(m_soft > 0) || m_shown.size() != count)
        return Poses(bones, count);

    const bool isFresh = IsFresh();
    const double passed = isFresh ? std::max(m_clock - *m_shownAt, 0.0) : 0;
    std::array<Part, 2 * MOST> parts;
    std::array<SplineWeights, MOST> weights, weightsEarly, weightsLate;
    Moments early{}, late{}, untilHit{};
    if (m_changed != 0)
        Around(true, early, late);
    std::uint32_t waits = 0;
    for (std::size_t i = 0; i < m_slots.size(); ++i)
    {
        waits |= m_slots[i].waits ? BitOf(i) : 0;
        untilHit[i] = -1; // Not worked out yet.
    }
    // The first `Hit` of those that count.
    const auto hitOf = [&](std::uint32_t aims)
    {
        double first = std::numeric_limits<double>::infinity();
        for (std::size_t i = 0; i < m_slots.size(); ++i)
        {
            if ((aims & BitOf(i)) == 0)
                continue;
            if (untilHit[i] < 0)
                untilHit[i] = UntilHit(m_slots[i]);
            first = std::min(first, untilHit[i]);
        }
        return first;
    };

    for (std::size_t i = 0; i < count; ++i)
    {
        Shown& bone = m_shown[i];
        if (!isFresh)
            bone = {};
        const TrackOfBone trackOf{i};
        const std::size_t all = Gather<Asks::Aim>(parts.data(), trackOf, i);
        const std::uint32_t aims = BitsOf(parts.data(), all, m_slots.data());
        std::uint32_t mayAim = bone.aims | aims;
        for (std::size_t slot = 0; waits != 0 && slot < m_slots.size(); ++slot)
            if ((waits & BitOf(slot)) != 0 && trackOf(m_slots[slot]) >= 0)
                mayAim |= BitOf(slot);
        const std::uint32_t changed = mayAim & m_changed;
        if (waits != 0 && changed != 0 && isFresh)
        {
            // Asked between a start and the first step after it: nothing goes on yet, so the bone stays as it is.
            bones[i] = bone.pose;
            continue;
        }
        Pose& aim = bones[i];
        Mix(aim, parts.data(), all, i, weights.data());
        Remainder& left = bone.remainder;
        if (aims == 0 && bone.aims == 0 && left.length > 0)
            aim = bone.rest;
        if ((changed & m_atOnce) != 0 || (changed == 0 && aims != bone.aims))
            left = {};
        else if (changed != 0)
        {
            Pose from = bone.pose;
            const bool wasStill = bone.aims == 0 && !(left.length > 0);
            double length = StillFades(i, passed) * m_soft;
            for (std::size_t slot = 0; slot < m_slots.size(); ++slot)
            {
                if ((changed & BitOf(slot)) == 0)
                    continue;
                length = std::max(length, m_lengths[slot] * m_soft);
                // Nobody moved it, so the pose that the caller gave says best where it is.
                if (wasStill && i < m_slots[slot].frozen.size())
                    from = Over(from, m_slots[slot].frozen[i]);
            }
            constexpr double LONGEST = 1000; // Of a change that makes sense.
            length = isFresh ? std::min({length, hitOf(aims), LONGEST}) : 0;
            left = {};
            if (length > 0)
            {
                Pose before, after;
                if (aims == 0) // Only what stopped moved it. It comes to rest where it is.
                    aim = before = after = bone.rest = from;
                else
                {
                    Mix(before, parts.data(), all, i, weightsEarly.data(), &early);
                    Mix(after, parts.data(), all, i, weightsLate.data(), &late);
                }
                const Step7 aimSpeed = StepTo(before, after);
                left =
                    BeginRemainder(from, bone.hasSpeed ? ToStep(bone.speed) : Step7{}, passed, aim, aimSpeed, length);
            }
        }
        else if (left.length > 0)
        {
            // Faster when it would not be gone at the `Hit` otherwise.
            const double rest = static_cast<double>(left.length) - left.passed, until = passed + hitOf(aims);
            const double goes = rest <= until ? passed : until > 0 ? rest * passed / until : rest;
            left.passed = ToFloat(left.passed + goes);
            if (goes >= rest || left.passed >= left.length)
                left = {};
        }
        if (left.length > 0)
            bones[i] = Moved(aim, StepAt(left, left.passed));
        bone.pose = Over(bone.pose, bones[i]);
        bone.aims = aims;
        bone.hasSpeed = false;
    }
    m_shownAt = m_clock;
    if (waits == 0)
    {
        m_changed = m_atOnce = 0;
        m_lengths = {};
    }
}

void Player::Values(Value* values, std::size_t count) noexcept
{
    std::array<Part, 2 * MOST> parts;
    for (std::size_t at = 0; at < count; ++at)
    {
        Value& to = values[at];
        to = {};
        const auto trackOf = [at](const Slot& slot)
        { return at < slot.binding->trackOfValue.size() ? slot.binding->trackOfValue[at] : -1; };
        // A frozen pose has no values: there is no bone of this number.
        const std::size_t all = Gather<Asks::Now>(parts.data(), trackOf, static_cast<std::size_t>(-1));

        std::array<double, 3> sum{};
        double shares = 0, largest = 0;
        for (std::size_t i = 0; i < all; ++i)
        {
            const Part& part = parts[i];
            if (part.share == 0)
                continue;
            Slot& slot = m_slots[static_cast<std::size_t>(part.slot - m_slots.data())];
            const Animation& a = *slot.binding->animation;
            const std::size_t track = static_cast<std::size_t>(part.track);
            const double time = *slot.playing.time;
            // Tracks of different sorts for one value do not mix: the first one says what it is.
            const auto isA = [&to](Value::Sort sort)
            {
                if (to.sort == Value::Sort::Nothing)
                    to.sort = sort;
                return to.sort == sort;
            };
            if (const std::optional<float> number = a.NumberAt(track, time); number && isA(Value::Sort::Number))
            {
                sum[0] += *number * part.share;
                shares += part.share;
            }
            if (const std::optional<Vec3> point = a.PointAt(track, time); point && isA(Value::Sort::Point))
            {
                sum[0] += point->x * part.share;
                sum[1] += point->y * part.share;
                sum[2] += point->z * part.share;
                shares += part.share;
            }
            std::optional<bool> yes = a.YesNoAt(track, time);
            for (auto& [remembered, memory] : slot.memories)
                if (remembered == track)
                    yes = a.YesNoSeen(track, memory, time,
                                      GoesRound(a) && slot.moved &&
                                          slot.time - slot.timeBefore >= (1 - slot.roundsOff) * (a.End() - a.Begin()));
            if (yes && isA(Value::Sort::YesNo) && part.share > largest)
            {
                to.yes = *yes;
                largest = part.share;
            }
        }
        if (shares > 0)
        {
            to.number = ToFloat(sum[0] / shares);
            to.point = {ToFloat(sum[0] / shares), ToFloat(sum[1] / shares), ToFloat(sum[2] / shares)};
        }
    }
}

double Player::ShareOf(Id id, std::size_t bone) const noexcept
{
    const Slot* slot = Find(id);
    if (!slot)
        return 0;
    std::array<Part, 2 * MOST> parts;
    const std::size_t all = Gather<Asks::Now>(parts.data(), TrackOfBone{bone}, bone);
    for (std::size_t i = 0; i < all; ++i)
        if (parts[i].slot == slot && !parts[i].frozen)
            return parts[i].share;
    return 0;
}

std::size_t Player::Passed(Id id, std::uint32_t* keys, std::size_t most) const noexcept
{
    const Slot* slot = Find(id);
    if (!slot || (slot->playing.state == State::Off && !slot->leaves) || slot->waits || !slot->playing.time)
        return 0;
    const Animation& a = *slot->binding->animation;
    const std::vector<TextKey>& texts = a.TextKeys();
    std::size_t count = 0;
    const auto tell = [&](std::size_t key)
    {
        if (count < most)
            keys[count] = static_cast<std::uint32_t>(key);
        ++count;
    };
    if (!slot->moved)
    {
        // The step in which it began has no way behind it, only the moment itself.
        for (std::size_t i = 0; i < texts.size() && slot->began; ++i)
            if (static_cast<double>(texts[i].time) == *slot->playing.time)
                tell(i);
        return count;
    }
    // In a loop a key comes by again and again. Counting how often it did, at the step before and now, tells it once
    // for each round and never twice, however the steps fall.
    const double length = a.End() - a.Begin();
    const double before = slot->timeBefore, now = slot->time, ownBefore = OwnTime(a, before);
    const auto passed = [&](double key)
    {
        if (GoesRound(a))
            return std::floor((now - key) / length) + slot->roundsOff > std::floor((before - key) / length);
        return before < key && key <= now;
    };
    for (const bool overTheSeam : {false, true})
        for (std::size_t i = 0; i < texts.size(); ++i)
            if ((texts[i].time <= ownBefore) == overTheSeam && passed(texts[i].time))
                tell(i);
    return count;
}

std::optional<Playing> Player::Get(Id id) const noexcept
{
    const Slot* slot = Find(id);
    if (!slot)
        return std::nullopt;
    return slot->playing;
}

bool Player::Set(Id id, const Playing& playing) noexcept
{
    Slot* slot = Find(id);
    const bool isBad = !Good(playing.weight) || !Good(playing.length) || !Good(playing.passed) ||
                       !std::isfinite(playing.offset) || !std::isfinite(playing.marksAhead) ||
                       (playing.time && !std::isfinite(*playing.time)) || !(playing.from >= 0 && playing.from <= 1) ||
                       (playing.standsAt && !std::isfinite(*playing.standsAt)) || playing.state > State::ChangingFrom;
    if (!slot || isBad)
        return false;
    const Animation& a = *slot->binding->animation;
    Playing& p = slot->playing;
    const Playing before = p;
    p = playing;
    if (p.time)
        p.time = OwnTime(a, *p.time);
    if (p.standsAt)
        p.standsAt = Within(a.Begin(), a.End(), AtEnd::Stay, *p.standsAt);
    // When this says where the bones should be from now on, they are there at once. How far a change is does not.
    const bool isSame = Stays(p.state) == Stays(before.state) && p.weight == before.weight &&
                        p.priority == before.priority && p.time == before.time && p.standsAt == before.standsAt &&
                        p.afresh == before.afresh && p.fromOffset == before.fromOffset;
    if ((Stays(p.state) || Stays(before.state)) && !isSame && m_soft > 0)
    {
        m_changed |= BitOf(id);
        m_atOnce |= BitOf(id);
    }
    const bool changes = p.state != State::Off && p.state != State::On;
    slot->time = slot->timeBefore = p.time.value_or(a.Begin());
    slot->waits = p.state != State::Off && (p.afresh || p.fromOffset || !p.time);
    slot->runs = p.state != State::Off && !slot->waits;
    slot->moved = slot->began = false;
    slot->wasSet = true;
    if (!changes || !p.standsAt)
        slot->frozen.clear();
    Weigh(*slot);
    slot->weightBefore = slot->weight;
    slot->easeBefore = slot->ease;
    return true;
}

bool Player::SetOffset(Id id, double offset) noexcept
{
    Slot* slot = Find(id);
    if (!slot || !std::isfinite(offset))
        return false;
    Playing& p = slot->playing;
    p.offset = offset;
    if (slot->waits && p.state != State::ChangingTo && (p.afresh || !slot->runs))
        p.fromOffset = true;
    return true;
}

double ChangeLength(const Animation& from, const Animation& to) noexcept
{
    double pictures = 0;
    for (const Animation* a : {&from, &to})
        for (const TextKey& key : a->TextKeys())
        {
            constexpr std::size_t WORD = 6;
            if (!BeginsWith(key.text, "blend:"))
                continue;
            double number = 0;
            std::size_t at = key.text.find_first_not_of(' ', WORD);
            for (; at < key.text.size() && key.text[at] >= '0' && key.text[at] <= '9'; ++at)
                number = std::min(number * 10 + (key.text[at] - '0'), 3000.0);
            pictures = std::max(pictures, number);
        }
    return pictures > 0 ? pictures / 30 : 0.1;
}
} // namespace septim::animation
