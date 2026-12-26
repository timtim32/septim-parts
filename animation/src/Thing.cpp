#include "septim/animation/Thing.h"

#include "Text.h"
#include "septim/animation/Clock.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <utility>

namespace septim::animation
{
namespace
{
// So close before its end an animation is at its end, so that rounding does not decide in which step it ends.
constexpr double NEARLY = 0.0001;
// So much of the past of a loop is kept on a load, and no more than that is ever asked.
constexpr double LONGEST_PAST = 300;

bool GoesRound(const Animation& a) { return a.Loops() && a.End() > a.Begin(); }
double OwnTime(const Animation& a, double time)
{
    return Within(a.Begin(), a.End(), a.Loops() ? AtEnd::StartAgain : AtEnd::Stay, time);
}

// What the first one says, and for the rest the second one.
void FillIn(Pose& pose, const Pose& other)
{
    if (!pose.hasPlace)
        pose.place = other.place;
    if (!pose.hasTurn)
        pose.turn = other.turn;
    if (!pose.hasSize)
        pose.size = other.size;
    pose.hasPlace = pose.hasPlace || other.hasPlace;
    pose.hasTurn = pose.hasTurn || other.hasTurn;
    pose.hasSize = pose.hasSize || other.hasSize;
}
} // namespace

std::shared_ptr<const NamedAnimations>
NamedAnimations::Make(const std::vector<std::shared_ptr<const Animation>>& animations, const Layout& layout) noexcept
{
    try
    {
        auto made = std::make_shared<NamedAnimations>();
        for (const std::shared_ptr<const Animation>& animation : animations)
        {
            made->m_bindings.push_back(Bind(animation, layout));
            if (!made->m_bindings.back())
                return nullptr;
        }
        made->m_bones = layout.bones.size();
        made->m_values = layout.values.size();
        return made;
    }
    catch (const std::exception&)
    {
        return nullptr;
    }
}

std::optional<std::uint32_t> NamedAnimations::Find(std::string_view name) const noexcept
{
    for (std::size_t i = 0; i < m_bindings.size(); ++i)
        if (detail::SameText(At(i).Name(), name))
            return static_cast<std::uint32_t>(i);
    return std::nullopt;
}

struct Thing::Working
{
    // One for each animation.
    struct One
    {
        Id id = NOBODY;                // Its number in the player, once it was used.
        bool starts = false;           // It was started, and has had no step since.
        bool played = false;           // As the last step began.
        std::optional<double> stoodAt; // The same: where it stood still during a change.
    };

    Player player;
    std::vector<One> ones;
    std::vector<Pose> kept; // Where the animations left the bones that nothing moves now.
    std::vector<Pose> room; // To work out poses in.
    std::vector<Value> keptValues;
    std::vector<Value> valueRoom;
    std::vector<bool> flipOnce;  // The next answer about this value is the other one, as that came and went.
    std::vector<PassedKey> keys; // Of the last step.
    std::vector<std::uint32_t> keyRoom;
    std::vector<std::uint32_t> ended;
    double clock = 0;
    bool waits = true; // Something was started, stopped or set since the last step.
};

Thing::Thing(std::shared_ptr<const NamedAnimations> animations) noexcept : m_animations(std::move(animations)) {}
Thing::~Thing() = default;
Thing::Thing(Thing&& other) noexcept = default;
Thing& Thing::operator=(Thing&& other) noexcept = default;

std::uint32_t Thing::NumberOf(std::string_view name) const noexcept
{
    return m_animations ? m_animations->Find(name).value_or(NOBODY) : NOBODY;
}

// All memory that a step needs is taken here.
bool Thing::Prepare() noexcept
{
    if (m_working)
        return true;
    try
    {
        auto working = std::make_unique<Working>();
        std::size_t keys = 0, most = 0; // A step tells each key at most once.
        for (std::size_t i = 0; i < m_animations->Count(); ++i)
        {
            const std::size_t count = m_animations->At(i).TextKeys().size();
            keys += count;
            most = std::max(most, count);
        }
        working->ones.resize(m_animations->Count());
        working->kept.resize(m_animations->m_bones);
        working->room.resize(m_animations->m_bones);
        working->keptValues.resize(m_animations->m_values);
        working->valueRoom.resize(m_animations->m_values);
        working->flipOnce.resize(m_animations->m_values);
        working->keys.reserve(keys);
        working->keyRoom.resize(most);
        working->ended.reserve(m_animations->Count());
        m_working = std::move(working);
        return true;
    }
    catch (const std::exception&)
    {
        return false;
    }
}

// The number of an animation in the player. When that is full, one that does not play makes room.
Id Thing::Ready(std::uint32_t number) noexcept
{
    if (!Prepare())
        return NOBODY;
    Working& w = *m_working;
    if (w.ones[number].id != NOBODY)
        return w.ones[number].id;
    const std::shared_ptr<const Binding>& binding = m_animations->m_bindings[number];
    Id id = w.player.Add(binding);
    for (std::size_t i = 0; i < w.ones.size() && id == NOBODY; ++i)
    {
        if (w.ones[i].id == NOBODY || w.player.Get(w.ones[i].id)->state != State::Off)
            continue;
        w.player.Remove(w.ones[i].id);
        w.ones[i].id = NOBODY;
        id = w.player.Add(binding);
    }
    w.ones[number].id = id;
    return id;
}

// Keeps the pose and the values as they are now, for when what gives them stops.
void Thing::Keep() noexcept
{
    Working& w = *m_working;
    w.player.Poses(w.room.data(), w.room.size());
    for (std::size_t i = 0; i < w.kept.size(); ++i)
    {
        FillIn(w.room[i], w.kept[i]);
        w.kept[i] = w.room[i];
    }
    if (w.keptValues.empty())
        return;
    // Asked twice, the second answer is the true one. The first one may be about what came and went, and has to be
    // told.
    w.player.Values(w.valueRoom.data(), w.valueRoom.size());
    for (std::size_t i = 0; i < w.keptValues.size(); ++i)
        if (w.valueRoom[i].sort != Value::Sort::Nothing)
            w.keptValues[i] = w.valueRoom[i];
    w.player.Values(w.valueRoom.data(), w.valueRoom.size());
    for (std::size_t i = 0; i < w.keptValues.size(); ++i)
        if (w.valueRoom[i].sort == Value::Sort::YesNo)
        {
            w.flipOnce[i] = w.flipOnce[i] || w.keptValues[i].yes != w.valueRoom[i].yes;
            w.keptValues[i] = w.valueRoom[i];
        }
}

void Thing::StopOthers(std::uint32_t one, std::uint32_t other) noexcept
{
    Working& w = *m_working;
    for (std::size_t i = 0; i < w.ones.size(); ++i)
        if (w.ones[i].id != NOBODY && i != one && i != other)
            w.player.Stop(w.ones[i].id);
    w.waits = m_isActive = true;
}

bool Thing::Play(std::string_view name, const PlaySettings& settings) noexcept
{
    const std::uint32_t number = NumberOf(name);
    if (number == NOBODY || !std::isfinite(settings.length) || settings.length < 0)
        return false;
    const Id id = Ready(number);
    if (id == NOBODY)
        return false;
    Working& w = *m_working;
    Keep();
    StartSettings start;
    start.length = settings.length;
    if (settings.length > 0)
    {
        for (std::size_t i = 0; i < w.room.size(); ++i)
        {
            w.room[i] = settings.now && i < settings.bones ? settings.now[i] : Pose();
            FillIn(w.room[i], w.kept[i]);
        }
        if (!w.player.ChangeFromPose(id, w.room.data(), w.room.size(), start))
            return false;
    }
    else
        w.player.Start(id, start);
    w.ones[number].starts = true;
    StopOthers(number, settings.stays.empty() ? NOBODY : NumberOf(settings.stays));
    return true;
}

bool Thing::GoOn(std::string_view name, std::string_view stays) noexcept
{
    const std::uint32_t number = NumberOf(name);
    const Id id = number == NOBODY ? NOBODY : Ready(number);
    if (id == NOBODY)
        return false;
    Working& w = *m_working;
    Keep();
    if (w.player.Get(id)->state == State::Off)
    {
        StartSettings start;
        start.afresh = false;
        w.player.Start(id, start);
        w.ones[number].starts = true;
    }
    StopOthers(number, stays.empty() ? NOBODY : NumberOf(stays));
    return true;
}

bool Thing::Stand(std::string_view name, bool atEnd) noexcept
{
    const std::uint32_t number = NumberOf(name);
    const Id id = number == NOBODY ? NOBODY : Ready(number);
    if (id == NOBODY)
        return false;
    Keep();
    StopOthers(NOBODY, NOBODY);
    Working& w = *m_working;
    const Animation& a = m_animations->At(number);
    const Binding& binding = *m_animations->m_bindings[number];
    Playing there;
    there.time = atEnd ? a.End() : a.Begin();
    w.player.Set(id, there); // From here it would go on.

    for (std::size_t i = 0; i < w.kept.size(); ++i)
    {
        if (binding.trackOfBone[i] < 0)
            continue;
        const std::size_t track = static_cast<std::size_t>(binding.trackOfBone[i]);
        Pose pose = a.PoseAt(track, *there.time);
        if (a.RootTrack() == track)
            pose.hasPlace = pose.hasTurn = false;
        FillIn(pose, w.kept[i]);
        w.kept[i] = pose;
    }
    for (std::size_t i = 0; i < w.keptValues.size(); ++i)
    {
        if (binding.trackOfValue[i] < 0)
            continue;
        const std::size_t track = static_cast<std::size_t>(binding.trackOfValue[i]);
        Value& value = w.keptValues[i];
        if (const std::optional<float> v = a.NumberAt(track, *there.time))
        {
            value = {};
            value.sort = Value::Sort::Number;
            value.number = *v;
        }
        else if (const std::optional<Vec3> p = a.PointAt(track, *there.time))
        {
            value = {};
            value.sort = Value::Sort::Point;
            value.point = *p;
        }
        else if (const std::optional<bool> yes = a.YesNoAt(track, *there.time))
        {
            value = {};
            value.sort = Value::Sort::YesNo;
            value.yes = *yes;
            w.flipOnce[i] = false;
        }
    }
    if (atEnd)
        m_last = number;
    return true;
}

void Thing::Stop() noexcept
{
    if (!IsPlaying())
        return;
    Keep();
    StopOthers(NOBODY, NOBODY);
}

bool Thing::StepNow(double clock) noexcept
{
    Working& w = *m_working;
    w.keys.clear();
    w.ended.clear();
    if (!std::isfinite(clock) || (!w.waits && clock == w.clock))
        return false;
    const bool changed = std::exchange(w.waits, false);
    w.clock = clock;
    m_isActive = IsPlaying();
    if (!m_isActive)
        return changed;

    bool fades = false;
    for (std::size_t i = 0; i < w.ones.size(); ++i)
    {
        Working::One& one = w.ones[i];
        one.played = false;
        if (one.id == NOBODY)
            continue;
        const Playing p = *w.player.Get(one.id);
        const bool starts = std::exchange(one.starts, false);
        if (p.state == State::Off)
            continue;
        const Animation& a = m_animations->At(i);
        one.played = true;
        one.stoodAt = p.standsAt;
        fades = fades || p.state == State::FadingOut || p.state == State::ChangingFrom;
        const double left = a.End() / a.Speed() - (clock + p.offset);
        if (!a.Loops() && !starts && !p.standsAt && left > 0 && left < NEARLY)
            w.player.SetOffset(one.id, p.offset + NEARLY);
    }
    if (fades) // Only from a save. It may be gone after this step.
        Keep();
    w.player.Step(clock);
    for (std::size_t i = 0; i < w.ones.size(); ++i)
    {
        const Working::One& one = w.ones[i];
        if (!one.played)
            continue;
        const Animation& a = m_animations->At(i);
        Playing p = *w.player.Get(one.id);
        if (one.stoodAt && !p.standsAt && p.state == State::On)
        {
            // A Player lets it run from the moment the change was over. Here it runs from this step.
            p.time = one.stoodAt;
            p.offset = *one.stoodAt / a.Speed() - clock;
            w.player.Set(one.id, p);
        }
        else
        {
            const std::size_t count = w.player.Passed(one.id, w.keyRoom.data(), w.keyRoom.size());
            for (std::size_t key = 0; key < count; ++key)
                w.keys.push_back({static_cast<std::uint32_t>(i), w.keyRoom[key]});
        }
        if (p.state == State::On && !a.Loops() && p.time && *p.time >= a.End())
            w.ended.push_back(static_cast<std::uint32_t>(i));
    }
    if (!w.ended.empty())
    {
        Keep(); // The pose of the end, worked out once.
        for (const std::uint32_t number : w.ended)
            w.player.Stop(w.ones[number].id);
        m_last = w.ended.back();
    }
    return true;
}

void Thing::ShiftClock(double by) noexcept
{
    if (!m_isActive || !std::isfinite(by) || !std::isfinite(m_working->clock + by))
        return;
    m_working->player.ShiftClock(by);
    m_working->clock += by;
}

Row<Thing::PassedKey> Thing::Passed() const noexcept
{
    return m_isActive ? Row<PassedKey>{m_working->keys.data(), m_working->keys.size()} : Row<PassedKey>{};
}
Row<std::uint32_t> Thing::Ended() const noexcept
{
    return m_isActive ? Row<std::uint32_t>{m_working->ended.data(), m_working->ended.size()} : Row<std::uint32_t>{};
}

bool Thing::IsPlaying() const noexcept
{
    if (!m_isActive)
        return false;
    const std::vector<Working::One>& ones = m_working->ones;
    return std::any_of(ones.begin(), ones.end(),
                       [this](const Working::One& one)
                       { return one.id != NOBODY && m_working->player.Get(one.id)->state != State::Off; });
}
bool Thing::IsPlaying(std::string_view name) const noexcept
{
    const std::optional<Playing> playing = Get(name);
    return playing && playing->state != State::Off;
}

std::optional<Playing> Thing::Get(std::string_view name) const noexcept
{
    const std::uint32_t number = NumberOf(name);
    if (number == NOBODY || !m_working)
        return std::nullopt;
    return m_working->player.Get(m_working->ones[number].id);
}

std::optional<std::uint32_t> Thing::Last() const noexcept
{
    return m_last == NOBODY ? std::nullopt : std::optional(m_last);
}
bool Thing::SetLast(std::string_view name) noexcept
{
    const std::uint32_t number = NumberOf(name);
    if (number == NOBODY)
        return false;
    m_last = number;
    return true;
}

void Thing::Poses(Pose* bones, std::size_t count) const noexcept
{
    if (!m_working)
    {
        std::fill(bones, bones + count, Pose());
        return;
    }
    const std::vector<Pose>& kept = m_working->kept;
    if (IsPlaying())
        m_working->player.Poses(bones, count);
    else
        std::fill(bones, bones + count, Pose());
    for (std::size_t i = 0; i < std::min(count, kept.size()); ++i)
        FillIn(bones[i], kept[i]);
}

void Thing::Values(Value* values, std::size_t count) noexcept
{
    if (!m_working)
    {
        std::fill(values, values + count, Value());
        return;
    }
    Working& w = *m_working;
    if (IsPlaying())
        w.player.Values(values, count);
    else
        std::fill(values, values + count, Value());
    for (std::size_t i = 0; i < std::min(count, w.keptValues.size()); ++i)
    {
        if (values[i].sort == Value::Sort::Nothing)
            values[i] = w.keptValues[i];
        if (w.flipOnce[i] && values[i].sort == Value::Sort::YesNo)
            values[i].yes = !w.keptValues[i].yes;
        w.flipOnce[i] = false;
    }
}

bool Thing::Save(SavedThing& to, double clock) const noexcept
{
    try
    {
        to = {};
        if (m_last != NOBODY)
            to.last = m_animations->At(m_last).Name();
        for (std::size_t i = 0; IsPlaying() && i < m_working->ones.size(); ++i)
        {
            const Working::One& one = m_working->ones[i];
            if (one.id == NOBODY)
                continue;
            const Animation& a = m_animations->At(i);
            Playing p = *m_working->player.Get(one.id);
            if (p.state == State::Off)
                continue;
            if (one.starts) // Its offset says nothing before the first step.
            {
                if (p.afresh)
                    p.time.reset();
                p.offset = p.time.value_or(a.Begin()) / a.Speed();
            }
            else
                p.offset += clock;
            to.playing.push_back({a.Name(), p});
        }
        return true;
    }
    catch (const std::exception&)
    {
        return false;
    }
}

bool Thing::Load(const SavedThing& saved, double clock, const Pose* now, std::size_t bones) noexcept
{
    if (!m_animations || !std::isfinite(clock))
        return false;
    m_working.reset();
    m_last = NOBODY;
    m_isActive = false;
    if (!Prepare())
        return false;
    Working& w = *m_working;
    if (!saved.last.empty())
        StandAtEnd(saved.last);
    for (const SavedThing::One& one : saved.playing)
    {
        const std::uint32_t number = NumberOf(one.name);
        Playing p = one.playing;
        if (number == NOBODY || p.state == State::Off || !std::isfinite(p.offset))
            continue;
        const Animation& a = m_animations->At(number);
        const double length = a.End() - a.Begin(), longest = LONGEST_PAST * a.Speed();
        const double run = p.offset * a.Speed() - a.Begin();
        if (GoesRound(a) && std::isfinite(run) && run > longest + length)
            p.offset = (a.Begin() + longest + std::fmod(run - longest, length)) / a.Speed();
        p.offset -= clock;
        p.fromOffset = false;
        p.follows = NOBODY;
        if (!p.afresh && !p.standsAt)
        {
            // The offset says it best. Only when the thing had not been stepped for a while its own time is another
            // one: then the first step catches up.
            const double own = OwnTime(a, (clock + p.offset) * a.Speed());
            double apart = std::fabs(own - p.time.value_or(own));
            if (GoesRound(a))
                apart = std::min(apart, length - apart);
            if (!(apart > 0.001))
                p.time = own;
        }
        const Id id = Ready(number);
        if (id == NOBODY)
            return false;
        if (p.state == State::ChangingTo && p.standsAt)
        {
            for (std::size_t i = 0; i < w.room.size(); ++i)
            {
                w.room[i] = w.kept[i];
                if (now && i < bones)
                    FillIn(w.room[i], now[i]);
            }
            w.player.ChangeFromPose(id, w.room.data(), w.room.size(), {});
        }
        if (!w.player.Set(id, p))
            w.player.Stop(id);
        w.ones[number].starts = p.afresh;
    }
    w.waits = m_isActive = true;
    return true;
}

std::size_t Thing::Past(double clock, double* moments, std::size_t most) const noexcept
{
    double past = 0;
    for (std::size_t i = 0; IsPlaying() && i < m_working->ones.size(); ++i)
    {
        const Working::One& one = m_working->ones[i];
        if (one.id == NOBODY || one.starts)
            continue;
        const Animation& a = m_animations->At(i);
        const Playing p = *m_working->player.Get(one.id);
        if (p.state != State::Off && !p.standsAt)
            past = std::max(past, clock + p.offset - a.Begin() / a.Speed());
    }
    past = std::min(past, LONGEST_PAST);
    if (!(past > 0) || !std::isfinite(clock))
        return 0;
    const double step = std::max(past / static_cast<double>(MOST_PAST), 1.0 / 60);
    const std::size_t count = std::min(static_cast<std::size_t>(std::ceil(past / step - 0.000001)), MOST_PAST);
    for (std::size_t i = 0; i < std::min(count, most); ++i)
        moments[i] = clock - past + static_cast<double>(i) * step;
    return count;
}
} // namespace septim::animation
