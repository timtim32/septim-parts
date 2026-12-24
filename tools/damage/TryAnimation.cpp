// Damaged animations. The part gets no file but plain data, filled by whoever reads the file. So here the data has a
// form in bytes of its own, only for this tool, and it is those bytes that are damaged.
#include "Reader.h"
#include "septim/animation/Animation.h"
#include "septim/animation/Player.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <variant>

namespace damage
{
namespace
{
using namespace septim::animation;

struct Out
{
    Bytes bytes;
    template <class T> void Raw(T& value)
    {
        const std::size_t old = bytes.size();
        bytes.resize(old + sizeof value);
        std::memcpy(&bytes[old], &value, sizeof value);
    }
};

// Zeros after the end.
struct In
{
    const std::uint8_t* at;
    std::size_t left;
    template <class T> void Raw(T& value)
    {
        const std::size_t size = std::min(sizeof value, left);
        value = T{};
        if (size > 0)
            std::memcpy(&value, at, size);
        at += size;
        left -= size;
    }
};

// One of the two goes over the data: Out writes it down, In fills it.
template <class F> class Form
{
public:
    explicit Form(F& form) : m_form(form) {}

    void All(AnimationData& data)
    {
        Text(data.name);
        Number(data.begin);
        Number(data.end);
        Number(data.speed);
        Yes(data.loops);
        Text(data.root);
        List(data.textKeys, [this](TextKey& key) { Number(key.time), Text(key.text); });
        List(data.tracks,
             [this](TrackData& track)
             {
                 for (std::string* text : {&track.target.node, &track.target.property, &track.target.controller,
                                           &track.target.which, &track.target.part})
                     Text(*text);
                 m_form.Raw(track.priority);
                 One(track.values);
             });
    }

private:
    template <class T> void Number(T& value)
    {
        static_assert(std::is_trivially_copyable_v<T>);
        m_form.Raw(value);
    }
    void Yes(bool& value)
    {
        std::uint8_t byte = value ? 1 : 0;
        m_form.Raw(byte);
        value = (byte & 1) != 0;
    }
    template <class T, class Each> void List(std::vector<T>& list, Each each)
    {
        Resize(list);
        for (T& item : list)
            each(item);
    }
    // Never more than there are bytes left: the memory of this data is not what is tried.
    template <class T> void Resize(T& list)
    {
        std::uint16_t count = static_cast<std::uint16_t>(list.size());
        m_form.Raw(count);
        if constexpr (std::is_same_v<F, In>)
            list.resize(std::min<std::size_t>(count, m_form.left));
    }
    void Text(std::string& text)
    {
        Resize(text);
        for (char& letter : text)
            m_form.Raw(letter);
    }
    template <class V> void Maybe(std::optional<V>& value, void (Form::*each)(V&))
    {
        bool there = value.has_value();
        Yes(there);
        if (there && !value)
            value.emplace();
        if (there)
            (this->*each)(*value);
    }
    template <class V> void One(Channel<V>& c)
    {
        Maybe(c.fixed, &Form::Number<V>);
        Number(c.kind);
        List(c.keys,
             [this](Key<V>& key)
             {
                 Number(key.time);
                 for (V* value : {&key.value, &key.arriving, &key.leaving})
                     Number(*value);
                 for (float* value : {&key.tension, &key.continuity, &key.bias})
                     Number(*value);
             });
        for (float* value : {&c.begin, &c.end, &c.offset, &c.halfRange})
            Number(*value);
        List(c.points, [this](V& point) { Number(point); });
        List(c.packedPoints, [this](std::int16_t& part) { Number(part); });
    }
    void One(PoseTrack& pose)
    {
        One(pose.place);
        Pick(pose.turn);
        One(pose.size);
    }
    void One(Angles& angles)
    {
        for (Channel<float>& angle : angles)
            One(angle);
    }
    void One(YesNoTrack& track)
    {
        Maybe(track.fixed, &Form::Yes);
        Yes(track.missesNothing);
        List(track.keys, [this](YesNoKey& key) { Number(key.time), Yes(key.value); });
    }
    void One(PathTrack& path)
    {
        One(path.curve);
        One(path.share);
        Number(path.followAxis);
    }
    void One(Track& track) { Pick(track); }
    template <class... T> void Pick(std::variant<T...>& value)
    {
        std::uint8_t sort = static_cast<std::uint8_t>(value.index());
        m_form.Raw(sort);
        if constexpr (std::is_same_v<F, In>)
        {
            void (*const make[])(std::variant<T...>&) = {[](std::variant<T...>& v) { v.template emplace<T>(); }...};
            make[sort % sizeof...(T)](value);
        }
        std::visit([this](auto& v) { this->One(v); }, value);
    }

    F& m_form;
};

float Some(Chance& chance) { return static_cast<float>(chance.Below(2001)) / 500.0f - 2.0f; }
void Fill(float& v, Chance& chance) { v = Some(chance); }
void Fill(Vec3& v, Chance& chance) { v = {Some(chance), Some(chance), Some(chance)}; }
void Fill(Turn& v, Chance& chance) { v = {1 + std::fabs(Some(chance)), Some(chance), Some(chance), Some(chance)}; }

template <class V> Channel<V> Any(Chance& chance)
{
    constexpr KeyKind KINDS[] = {KeyKind::Straight, KeyKind::Slopes, KeyKind::Tcb, KeyKind::Step};
    Channel<V> channel;
    channel.kind = KINDS[chance.Below(4)];
    channel.end = 2;
    const std::size_t count = 1 + chance.Below(6), form = chance.Below(5);
    if (form == 0)
        Fill(channel.fixed.emplace(), chance);
    else if (form == 1)
    {
        channel.points.resize(3 + count);
        for (V& point : channel.points)
            Fill(point, chance);
    }
    else if (form == 2)
    {
        for (std::size_t i = 0; i < (3 + count) * (sizeof(V) / sizeof(float)); ++i)
            channel.packedPoints.push_back(static_cast<std::int16_t>(static_cast<int>(chance.Below(65535)) - 32767));
        channel.halfRange = 2;
    }
    else
    {
        channel.keys.resize(count);
        for (std::size_t i = 0; i < count; ++i)
        {
            Key<V>& key = channel.keys[i];
            key.time = static_cast<float>(i) * 0.4f;
            Fill(key.value, chance);
            Fill(key.arriving, chance);
            Fill(key.leaving, chance);
            key.tension = Some(chance) / 2;
            key.continuity = Some(chance) / 2;
            key.bias = Some(chance) / 2;
        }
    }
    return channel;
}

Track AnyTrack(Chance& chance, std::size_t sort)
{
    if (sort == 0)
        return PoseTrack{Any<Vec3>(chance), Any<Turn>(chance), Any<float>(chance)};
    if (sort == 1)
        return PoseTrack{Any<Vec3>(chance), Angles{Any<float>(chance), Any<float>(chance), Any<float>(chance)},
                         Any<float>(chance)};
    if (sort == 2)
        return Any<float>(chance);
    if (sort == 3)
        return Any<Vec3>(chance);
    if (sort == 4)
        return YesNoTrack{std::nullopt, {{0, true}, {0.5f, false}, {1.5f, true}}, chance.OneIn(2)};
    PathTrack path;
    while (path.curve.keys.empty())
        path.curve = Any<Vec3>(chance);
    path.share = Any<float>(chance);
    path.followAxis = static_cast<int>(chance.Below(3));
    return path;
}

const char* const NODES[] = {"Bip01", "Arm", "Door", "Lamp", "Lid", "Boat"};

std::vector<Good> Files()
{
    std::vector<Good> files;
    Chance chance(7);
    for (std::size_t i = 0; i < 40; ++i)
    {
        AnimationData data;
        data.name = "Walk";
        data.end = 2;
        data.loops = i % 2 == 0;
        data.root = "Bip01";
        data.textKeys = {{0, "start"}, {0.4f, "m:L"}, {1.2f, "m:R\r\nBlend: 6"}, {2, "end"}};
        if (i < 6) // One track alone, and then all of them.
            data.tracks.push_back({AnyTrack(chance, i), {NODES[i], "", "", "", ""}, 20});
        else
            for (std::size_t sort = 0; sort < 6; ++sort)
                data.tracks.push_back({AnyTrack(chance, sort), {NODES[sort], "", "", "", ""}, 20});
        Out out;
        Form<Out>(out).All(data);
        files.push_back({"animation " + std::to_string(i), std::move(out.bytes)});
    }
    return files;
}

bool Finite(const Vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
bool Fine(const Turn& t)
{
    const double square = double{t.w} * t.w + double{t.x} * t.x + double{t.y} * t.y + double{t.z} * t.z;
    return std::fabs(square - 1) < 1e-4;
}
bool Fine(const Pose& pose) { return Finite(pose.place) && std::isfinite(pose.size) && Fine(pose.turn); }

bool Ask(const Animation& animation)
{
    constexpr double MOST = std::numeric_limits<float>::max(), ENDLESS = std::numeric_limits<double>::infinity();
    bool good = Finite(animation.RootWay());
    for (std::size_t track = 0; track <= animation.TrackCount(); ++track)
    {
        YesNoMemory memory;
        for (const double time :
             {0.0, -1.0, 1e-30, 0.3, 0.8, 1.0, 1.9, 2.0, 5.0, MOST, -MOST, 1e300, ENDLESS, -ENDLESS})
        {
            good = good && Fine(animation.PoseAt(track, time));
            good = good && std::isfinite(animation.NumberAt(track, time).value_or(0));
            good = good && Finite(animation.PointAt(track, time).value_or(Vec3()));
            animation.YesNoAt(track, time);
            animation.YesNoSeen(track, memory, time);
        }
    }
    return good;
}

bool Play(const std::shared_ptr<const Animation>& animation, Chance& chance)
{
    Layout layout;
    for (const char* node : NODES)
        layout.bones.push_back(node);
    for (std::size_t track = 0; track < std::min<std::size_t>(animation->TrackCount(), 20); ++track)
        layout.values.push_back(animation->TargetOf(track));
    Player player;
    const std::shared_ptr<const Binding> binding = Bind(animation, layout);
    const Id a = player.Add(binding), b = player.Add(binding);
    std::vector<Pose> poses(layout.bones.size());
    std::vector<Value> values(layout.values.size());
    StartSettings settings;
    settings.length = 0.2;
    player.Start(a);
    double clock = 10;
    for (int step = 0; step < 24; ++step)
    {
        if (step == 6)
            player.MatchedChange(a, b, settings) || player.CrossFade(a, b, settings);
        if (step == 18)
            player.ChangeFromPose(a, poses.data(), poses.size(), settings);
        clock += chance.OneIn(8) ? 100.0 : 0.05;
        player.Step(clock);
        player.Poses(poses.data(), poses.size());
        player.Values(values.data(), values.size());
        for (const Pose& pose : poses)
            if (!Fine(pose))
                return false;
        for (const Value& value : values)
            if (!std::isfinite(value.number) || !Finite(value.point))
                return false;
        const RootMotion root = player.TakeRoot();
        if (!std::isfinite(root.x) || !std::isfinite(root.y) || !std::isfinite(root.z) || !Fine(root.turn))
            return false;
        std::uint32_t keys[4];
        player.Passed(a, keys, std::size(keys));
    }
    return true;
}

void Try(const std::string&, const std::uint8_t* bytes, std::size_t size, Chance& chance, Answer& answer)
{
    AnimationData data;
    In in{bytes, size};
    Form<In>(in).All(data);
    // Lists whose number is damaged go on with zeros behind the end, so the data can be larger than the bytes.
    Out whole;
    Form<Out>(whole).All(data);
    answer.size = whole.bytes.size();
    answer.Begin();
    std::string error;
    std::optional<Animation> made = Animation::Make(data, error);
    answer.Said(made.has_value(), error);
    if (!made)
        return;
    if (!Ask(*made))
        answer.Wrong("an answer that is not finite, or a turn that is not of length one");
    if (!Play(std::make_shared<const Animation>(std::move(*made)), chance))
        answer.Wrong("a player with a number that is not finite, or a turn that is not of length one");
}
} // namespace

// A track of a few bytes with short names takes some hundreds in memory.
const Reader ANIMATION{"animation", 20000, 30, Files, Try};
} // namespace damage
