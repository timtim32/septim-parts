#include "septim/animation/Movers.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <limits>
#include <utility>

namespace septim::animation
{
namespace
{
constexpr double BEFORE_ALL = -std::numeric_limits<double>::infinity();

bool Same(const Vec3& a, const Vec3& b) { return a.x == b.x && a.y == b.y && a.z == b.z; }
bool Same(const Pose& a, const Pose& b)
{
    return Same(a.place, b.place) && a.turn.w == b.turn.w && a.turn.x == b.turn.x && a.turn.y == b.turn.y &&
           a.turn.z == b.turn.z && a.size == b.size;
}
// Of one mover, so what it says is the same sort of value.
bool Same(const MoverValue& a, const MoverValue& b)
{
    switch (a.sort)
    {
    case MoverValue::Sort::Number:
        return a.number == b.number;
    case MoverValue::Sort::Point:
        return Same(a.point, b.point);
    case MoverValue::Sort::YesNo:
        return a.yes == b.yes;
    case MoverValue::Sort::Bone:
        return Same(a.bone, b.bone);
    default:
        return true;
    }
}

MoverValue ValueAt(const Mover& mover, double time)
{
    using Sort = MoverValue::Sort;
    MoverValue value;
    const Animation& a = *mover.values;
    if (a.MovesBone(mover.track))
    {
        value.bone = a.PoseAt(mover.track, time);
        if (value.bone.hasPlace || value.bone.hasTurn || value.bone.hasSize)
            value.sort = Sort::Bone;
    }
    else if (const std::optional<float> number = a.NumberAt(mover.track, time))
    {
        value.sort = Sort::Number;
        value.number = *number;
    }
    else if (const std::optional<Vec3> point = a.PointAt(mover.track, time))
    {
        value.sort = Sort::Point;
        value.point = *point;
    }
    else if (const std::optional<bool> yes = a.YesNoAt(mover.track, time))
    {
        value.sort = Sort::YesNo;
        value.yes = *yes;
    }
    return value;
}

// Whether no later moment of the clock gives another own time.
bool IsOver(const Controller& c, double clock)
{
    if (!(c.end > c.begin) || c.speed == 0)
        return true;
    if (c.atEnd != AtEnd::Stay)
        return false;
    const double time = clock * c.speed + c.phase;
    return c.speed > 0 ? time >= c.end : time <= c.begin;
}
} // namespace

std::shared_ptr<const MoverList> MoverList::Make(std::vector<Mover> movers) noexcept
{
    for (const Mover& mover : movers)
    {
        const Controller& c = mover.controller;
        if (!mover.values || mover.track >= mover.values->TrackCount() || !std::isfinite(c.begin) ||
            !std::isfinite(c.end) || !std::isfinite(c.speed) || !std::isfinite(c.phase))
            return nullptr;
    }
    try
    {
        auto made = std::make_shared<MoverList>();
        for (const Mover& mover : movers)
            made->m_changes.push_back(mover.values->Changes(mover.track));
        made->m_movers = std::move(movers);
        return made;
    }
    catch (const std::exception&)
    {
        return nullptr;
    }
}

std::optional<double> MoverList::Longest() const noexcept
{
    std::optional<double> longest;
    for (const Mover& mover : m_movers)
        longest = std::max(longest.value_or(0), mover.controller.end - mover.controller.begin);
    return longest;
}

Movers::Movers(std::shared_ptr<const MoverList> list) noexcept : m_clock(BEFORE_ALL)
{
    if (!list)
        return;
    try
    {
        // All memory that a step needs is taken here.
        m_states.resize(list->Count());
        m_awake.reserve(list->Count());
        m_told.reserve(list->Count());
    }
    catch (const std::exception&)
    {
        m_states.clear();
        return;
    }
    m_list = std::move(list);
    for (std::size_t i = 0; i < m_states.size(); ++i)
    {
        m_states[i].phase = m_list->At(i).controller.phase;
        m_states[i].on = !m_list->At(i).sinceStart;
        if (m_states[i].on)
            Wake(i);
    }
}

// The row has room for all, so this takes no memory.
void Movers::Wake(std::size_t mover) noexcept
{
    const std::uint32_t number = static_cast<std::uint32_t>(mover);
    const auto place = std::lower_bound(m_awake.begin(), m_awake.end(), number);
    if (place == m_awake.end() || *place != number)
        m_awake.insert(place, number);
}

void Movers::Start(std::size_t mover, std::optional<double> at) noexcept
{
    if (mover >= m_states.size() || (at && !std::isfinite(*at)))
        return;
    State& state = m_states[mover];
    state.on = state.started = true;
    state.starts = !at;
    if (at)
        state.since = *at + m_ahead;
    Wake(mover);
}

void Movers::Stop(std::size_t mover) noexcept
{
    if (mover >= m_states.size())
        return;
    State& state = m_states[mover];
    state.time = TimeOf(mover).value_or(0);
    state.on = false; // The next step takes it out of the row.
    if (state.starts) // It never had a step, so there is no moment that it could count from.
        state.starts = state.started = false;
}

void Movers::StartAll(std::optional<double> at) noexcept
{
    for (std::size_t i = 0; i < m_states.size(); ++i)
        Start(i, at);
}
void Movers::StopAll() noexcept
{
    for (std::size_t i = 0; i < m_states.size(); ++i)
        Stop(i);
}

void Movers::GoOn(std::size_t mover) noexcept
{
    if (mover >= m_states.size() || (m_list->At(mover).sinceStart && !m_states[mover].started))
        return;
    m_states[mover].on = true;
    Wake(mover);
}

bool Movers::IsOn(std::size_t mover) const noexcept { return mover < m_states.size() && m_states[mover].on; }

void Movers::SetPhase(std::size_t mover, double phase) noexcept
{
    if (mover >= m_states.size() || !std::isfinite(phase))
        return;
    m_states[mover].phase = phase;
    if (m_states[mover].on)
        Wake(mover);
}

std::optional<double> Movers::TimeOf(std::size_t mover) const noexcept
{
    if (mover >= m_states.size() || !m_states[mover].told)
        return std::nullopt;
    if (!m_states[mover].on || m_states[mover].starts)
        return m_states[mover].time;
    return septim::animation::TimeOf(ControllerOf(mover), CountOf(mover));
}

double Movers::CountOf(std::size_t mover) const noexcept
{
    const double now = m_clock + m_ahead;
    return m_list->At(mover).sinceStart ? std::max(now - m_states[mover].since, 0.0) : now;
}
Controller Movers::ControllerOf(std::size_t mover) const noexcept
{
    Controller controller = m_list->At(mover).controller;
    controller.phase = m_states[mover].phase;
    return controller;
}

Row<std::uint32_t> Movers::StepNow(double clock) noexcept
{
    m_told.clear();
    if (!std::isfinite(clock))
        return {};
    if (clock < m_clock)
        for (std::size_t i = 0; i < m_states.size(); ++i)
            if (m_states[i].on)
                Wake(i);
    m_clock = clock;
    std::size_t left = 0;
    for (const std::uint32_t number : m_awake)
    {
        State& state = m_states[number];
        if (!state.on)
            continue;
        if (std::exchange(state.starts, false))
            state.since = clock + m_ahead;
        const Controller controller = ControllerOf(number);
        const double counts = CountOf(number);
        const double time = septim::animation::TimeOf(controller, counts);
        if (!state.told || time != state.time)
        {
            const MoverValue value = ValueAt(m_list->At(number), time);
            if (value.sort != MoverValue::Sort::Nothing && (!state.told || !Same(value, state.value)))
            {
                state.value = value;
                m_told.push_back(number);
            }
            state.time = time;
            state.told = true;
        }
        if (m_list->m_changes[number] && !IsOver(controller, counts))
            m_awake[left++] = number;
    }
    m_awake.resize(left);
    return {m_told.data(), m_told.size()};
}

void Movers::ShiftClock(double by) noexcept
{
    if (!std::isfinite(by) || !std::isfinite(m_ahead - by))
        return;
    m_ahead -= by;
    m_clock += by;
}

std::uint32_t PictureOf(float value, std::uint32_t pictures) noexcept
{
    if (pictures == 0)
        return 0;
    const double picture = std::floor(static_cast<double>(value) + 0.01);
    return picture >= 0 && picture < pictures ? static_cast<std::uint32_t>(picture) : pictures - 1;
}

Vec3 ColourOf(const Vec3& value) noexcept
{
    const auto within = [](float v) { return v > 0 ? std::min(v, 1.0f) : 0.0f; };
    return {within(value.x), within(value.y), within(value.z)};
}
} // namespace septim::animation
