#include "Tracks.h"

#include <cstddef>
#include <cstdint>
#include <utility>

namespace septim::moving_models
{
using namespace models;
namespace
{
// Both say that there is no curve. The files of the game have the second one: models/FORMAT.md.
bool IsNone(std::uint32_t first) { return first == 0xFFFFFFFF || first == 0xFFFF; }
constexpr std::uint8_t NEITHER = 2; // For yes or no: the file says nothing.

animation::Turn TurnOf(const Quat& from) { return {from.w, from.x, from.y, from.z}; }

void Read(const float* from, float& to) { to = from[0]; }
void Read(const float* from, animation::Vec3& to) { to = {from[0], from[1], from[2]}; }
void Read(const float* from, animation::Turn& to) { to = {from[0], from[1], from[2], from[3]}; }

template <int N, class V> void TakeKeys(const Keys<N>& from, animation::Channel<V>& to)
{
    if (from.count == 0)
        return;
    to.kind = static_cast<animation::KeyKind>(from.type); // The same numbers. Make refuses those that are none.
    to.keys.resize(from.count);
    for (std::uint32_t i = 0; i < from.count; ++i)
    {
        animation::Key<V>& key = to.keys[i];
        key.time = from.Time(i);
        Read(from.Value(i), key.value);
        if (from.type == KeyType::Quadratic && N != 4) // Turns have no slopes in the file.
        {
            Read(from.More(i), key.arriving);
            Read(from.More(i) + N, key.leaving);
        }
        else if (from.type == KeyType::Tbc)
        {
            key.tension = from.More(i)[0];
            key.bias = from.More(i)[1];
            key.continuity = from.More(i)[2];
        }
    }
}

// Four points or more of `N` numbers each, from the number `first` on.
template <int N, class V>
bool TakeCurve(const Model& model, const SplineInterpolator& from, std::uint32_t first, animation::Channel<V>& to)
{
    if (IsNone(first))
        return true;
    const SplineData* const data = model.Get(from.data);
    const SplineBasis* const basis = model.Get(from.basis);
    if (!data || !basis || std::uint64_t{first} + std::uint64_t{basis->points} * N > data->floats.size())
        return false;
    to.begin = from.start;
    to.end = from.stop;
    to.points.resize(basis->points);
    for (std::uint32_t i = 0; i < basis->points; ++i)
        Read(data->floats.begin() + first + std::size_t{i} * N, to.points[i]);
    return true;
}
template <int N, class V>
bool TakePacked(const Model& model, const SplineInterpolator& from, std::uint32_t first, float offset, float halfRange,
                animation::Channel<V>& to)
{
    if (IsNone(first))
        return true;
    const SplineData* const data = model.Get(from.data);
    const SplineBasis* const basis = model.Get(from.basis);
    if (!data || !basis || std::uint64_t{first} + std::uint64_t{basis->points} * N > data->shorts.size())
        return false;
    to.begin = from.start;
    to.end = from.stop;
    to.offset = offset;
    to.halfRange = halfRange;
    const std::int16_t* const points = data->shorts.begin() + first;
    to.packedPoints.assign(points, points + std::size_t{basis->points} * N);
    return true;
}

Taken Whole(bool good) { return good ? Taken::Yes : Taken::Damaged; }

void TakePose(const TransformData& from, animation::PoseTrack& to)
{
    TakeKeys(from.translations, to.place);
    TakeKeys(from.scales, to.size);
    if (from.rotationType == KeyType::Xyz)
    {
        animation::Angles angles;
        for (std::size_t i = 0; i < 3; ++i)
            TakeKeys(from.angles[i], angles[i]);
        to.turn = std::move(angles);
    }
    else
        TakeKeys(from.rotations, std::get<animation::Channel<animation::Turn>>(to.turn));
}

animation::PoseTrack Standing(const Vec3& place, const Quat& turn, float size)
{
    animation::PoseTrack track;
    track.place.fixed = PointOf(place);
    std::get<animation::Channel<animation::Turn>>(track.turn).fixed = TurnOf(turn);
    track.size.fixed = size;
    return track;
}

animation::YesNoTrack YesNoOf(const Array<ByteKey>& keys)
{
    animation::YesNoTrack track;
    track.keys.reserve(keys.size());
    for (const ByteKey& key : keys)
        track.keys.push_back({key.time, key.value != 0});
    return track;
}
} // namespace

animation::Channel<float> NumbersOf(const Keys<1>& from)
{
    animation::Channel<float> to;
    TakeKeys(from, to);
    return to;
}
animation::Vec3 PointOf(const Vec3& from) { return {from.x, from.y, from.z}; }

Taken TrackOf(const Model& model, const Interpolator* from, animation::Track& to)
{
    if (!from || As<BlendInterpolator>(from))
        return Taken::NoValue;
    if (const auto* pose = As<TransformInterpolator>(from))
    {
        animation::PoseTrack track = Standing(pose->translation, pose->rotation, pose->scale);
        if (const TransformData* data = model.Get(pose->data))
            TakePose(*data, track);
        to = std::move(track);
        return Taken::Yes;
    }
    if (const auto* s = As<SplineTransform>(from))
    {
        animation::PoseTrack track = Standing(s->translation, s->rotation, s->scale);
        auto& turn = std::get<animation::Channel<animation::Turn>>(track.turn);
        bool good;
        if (const auto* p = As<PackedSplineTransform>(from))
            good =
                TakePacked<3>(model, *s, s->translationOffset, p->translationBias, p->translationFactor, track.place) &&
                TakePacked<4>(model, *s, s->rotationOffset, p->rotationBias, p->rotationFactor, turn) &&
                TakePacked<1>(model, *s, s->scaleOffset, p->scaleBias, p->scaleFactor, track.size);
        else
            good = TakeCurve<3>(model, *s, s->translationOffset, track.place) &&
                   TakeCurve<4>(model, *s, s->rotationOffset, turn) &&
                   TakeCurve<1>(model, *s, s->scaleOffset, track.size);
        to = std::move(track);
        return Whole(good);
    }
    if (const auto* path = As<PathInterpolator>(from))
    {
        const Vec3Data* const curve = model.Get(path->path);
        const FloatData* const share = model.Get(path->percent);
        if (!curve || !share || path->raw5 > 2)
            return Taken::Damaged;
        animation::PathTrack track;
        TakeKeys(curve->keys, track.curve);
        TakeKeys(share->keys, track.share);
        track.followAxis = path->raw5;
        to = std::move(track);
        return Taken::Yes;
    }
    if (const auto* number = As<FloatInterpolator>(from))
    {
        animation::Channel<float> track;
        track.fixed = number->value;
        if (const FloatData* data = model.Get(number->data))
            TakeKeys(data->keys, track);
        to = std::move(track);
        return Taken::Yes;
    }
    if (const auto* packed = As<PackedSplineFloat>(from))
    {
        animation::Channel<float> track;
        track.fixed = packed->value;
        const bool good = TakePacked<1>(model, *packed, packed->offset, packed->bias, packed->factor, track);
        to = std::move(track);
        return Whole(good);
    }
    if (const auto* point = As<Vec3Interpolator>(from))
    {
        animation::Channel<animation::Vec3> track;
        track.fixed = PointOf(point->value);
        if (const Vec3Data* data = model.Get(point->data))
            TakeKeys(data->keys, track);
        to = std::move(track);
        return Taken::Yes;
    }
    if (const auto* yes = As<ByteInterpolator>(from))
    {
        animation::YesNoTrack track;
        if (const ByteData* data = model.Get(yes->data))
            track = YesNoOf(data->keys.keys);
        if (yes->value != NEITHER)
            track.fixed = yes->value != 0;
        track.missesNothing = from->kind == Kind::NiBoolTimelineInterpolator;
        to = std::move(track);
        return Taken::Yes;
    }
    return Taken::NotTaken;
}

Taken TrackOf(const Model& model, const SingleController& from, animation::Track& to)
{
    if (const Interpolator* const values = model.Get(from.interpolator))
        return TrackOf(model, values, to);
    const Block* const data = model.Get<Block>(from.data);
    if (!data)
        return Taken::NoValue;
    if (const auto* pose = As<TransformData>(data))
    {
        animation::PoseTrack track;
        TakePose(*pose, track);
        to = std::move(track);
    }
    else if (const auto* number = As<FloatData>(data))
        to = NumbersOf(number->keys);
    else if (const auto* point = As<Vec3Data>(data))
    {
        animation::Channel<animation::Vec3> track;
        TakeKeys(point->keys, track);
        to = std::move(track);
    }
    else if (const auto* yes = As<VisibilityKeys>(data))
        to = YesNoOf(yes->keys);
    else
        return Taken::NotTaken;
    return Taken::Yes;
}
} // namespace septim::moving_models
