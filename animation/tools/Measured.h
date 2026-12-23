// Reads the measurements of the describing side: every key of a track as one line of JSON.
#ifndef SEPTIM_ANIMATION_MEASURED_H
#define SEPTIM_ANIMATION_MEASURED_H

#include "Json.h"
#include "septim/animation/AnimationData.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace measured
{
using namespace septim::animation;

inline void Fill(float& to, const json::Value& v, std::size_t from = 0)
{
    to = v.list.empty() ? v.Float() : v.list[from].Float();
}
inline void Fill(Vec3& to, const json::Value& v, std::size_t from = 0)
{
    to = {v.list[from].Float(), v.list[from + 1].Float(), v.list[from + 2].Float()};
}
inline void Fill(Turn& to, const json::Value& v, std::size_t from = 0)
{
    to = {v.list[from].Float(), v.list[from + 1].Float(), v.list[from + 2].Float(), v.list[from + 3].Float()};
}

template <typename V>
Channel<V> ReadChannel(const json::Value& track, const char* name, const json::Value* fixed)
{
    constexpr std::size_t WIDTH = sizeof(V) / sizeof(float);
    Channel<V> channel;
    if (fixed)
        Fill(channel.fixed.emplace(), *fixed);
    const json::Value* v = track.Find(name);
    if (!v)
        return channel;
    const std::string kind = v->Find("kind")->text;
    if (kind == "spline" || kind == "packed spline")
    {
        Fill(channel.begin, *track.Find("begin"));
        Fill(channel.end, *track.Find("end"));
        for (const json::Value& point : v->Find("points")->list)
        {
            if (kind == "spline")
                Fill(channel.points.emplace_back(), point);
            else if (point.list.empty())
                channel.packedPoints.push_back(static_cast<std::int16_t>(point.number));
            else
                for (const json::Value& part : point.list)
                    channel.packedPoints.push_back(static_cast<std::int16_t>(part.number));
        }
        if (kind == "packed spline")
        {
            Fill(channel.offset, *v->Find("offset"));
            Fill(channel.halfRange, *v->Find("half range"));
        }
        return channel;
    }
    channel.kind = kind == "linear"   ? KeyKind::Straight
                   : kind == "bezier" ? KeyKind::Slopes
                   : kind == "tcb"    ? KeyKind::Tcb
                   : kind == "step"   ? KeyKind::Step
                                      : static_cast<KeyKind>(0);
    for (const json::Value& from : v->Find("keys")->list)
    {
        Key<V> key;
        key.time = from.list[0].Float();
        Fill(key.value, from, 1);
        if (channel.kind == KeyKind::Slopes && from.list.size() >= 1 + 3 * WIDTH)
        {
            Fill(key.arriving, from, 1 + WIDTH);
            Fill(key.leaving, from, 1 + 2 * WIDTH);
        }
        if (channel.kind == KeyKind::Tcb)
        {
            key.tension = from.list[1 + WIDTH].Float();
            key.continuity = from.list[2 + WIDTH].Float();
            key.bias = from.list[3 + WIDTH].Float();
        }
        channel.keys.push_back(key);
    }
    return channel;
}

inline Track ReadTrack(const json::Value& line)
{
    const std::string sort = line.Find("track")->text;
    if (sort.find("Path") != std::string::npos)
    {
        PathTrack track;
        track.curve = ReadChannel<Vec3>(line, "path", nullptr);
        track.share = ReadChannel<float>(line, "along", nullptr);
        track.followAxis = static_cast<int>(line.Find("axis")->number);
        return track;
    }
    if (const json::Value* pose = line.Find("pose"))
    {
        PoseTrack track;
        track.place = ReadChannel<Vec3>(line, "place", pose->Find("place"));
        track.size = ReadChannel<float>(line, "size", pose->Find("size"));
        if (line.Find("turn-x") || line.Find("turn-y") || line.Find("turn-z"))
            track.turn =
                Angles{ReadChannel<float>(line, "turn-x", nullptr), ReadChannel<float>(line, "turn-y", nullptr),
                       ReadChannel<float>(line, "turn-z", nullptr)};
        else
            track.turn = ReadChannel<Turn>(line, "turn", pose->Find("turn"));
        return track;
    }
    const json::Value* constant = line.Find("constant");
    if (sort.find("Point3") != std::string::npos)
        return ReadChannel<Vec3>(line, "value", constant);
    const Channel<float> number = ReadChannel<float>(line, "value", constant);
    if (sort.find("Bool") == std::string::npos)
        return number;
    YesNoTrack track;
    if (number.fixed && *number.fixed != 2) // The files write 2 where there is no value.
        track.fixed = *number.fixed != 0;
    for (const Key<float>& key : number.keys)
        track.keys.push_back({key.time, key.value != 0});
    return track;
}
} // namespace measured

#endif
