// What goes into an animation: plain data, filled by whoever reads the file. animation/BEHAVIOUR.md says what it means.
#ifndef SEPTIM_ANIMATION_ANIMATION_DATA_H
#define SEPTIM_ANIMATION_ANIMATION_DATA_H

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace septim::animation
{
struct Vec3
{
    float x = 0, y = 0, z = 0;
};

// Turns a column vector, right-handed. The same turn with all signs changed is the same turn.
struct Turn
{
    float w = 1, x = 0, y = 0, z = 0;
};

// How to go from one key to the next. The numbers are those of the files, so that a caller can cast what it read:
// Animation::Make refuses every other number. Kind 4, a turn by three angles, is Angles below.
enum class KeyKind : std::uint32_t
{
    Straight = 1,
    Slopes = 2,
    Tcb = 3, // Tension, continuity, bias.
    Step = 5,
};

template <typename V> struct Key
{
    float time = 0;
    V value{};
    V arriving{}, leaving{};                     // Only for Slopes, and not used for turns.
    float tension = 0, continuity = 0, bias = 0; // Only for Tcb.
};

// How one value changes over time: by keys, by the points of a spline, or not at all. V is float, Vec3 or Turn.
template <typename V> struct Channel
{
    // The value when there are no keys and no points. Nothing, or the -3.4028235e38 of the files: the track does not
    // say anything about it.
    std::optional<V> fixed;

    // In order of time. Two keys at one moment make a jump.
    KeyKind kind = KeyKind::Straight;
    std::vector<Key<V>> keys;

    // A cubic B-spline from begin to end, with 4 points or more, plain or packed. A packed point has a number for each
    // part of V, and its value is number / 32767 * halfRange + offset.
    float begin = 0, end = 0;
    std::vector<V> points;
    std::vector<std::int16_t> packedPoints;
    float offset = 0, halfRange = 0;
};

using Angles = std::array<Channel<float>, 3>; // About x, y and z in radians: first x, then y, then z.

struct PoseTrack
{
    Channel<Vec3> place;
    std::variant<Channel<Turn>, Angles> turn;
    Channel<float> size;
};

struct YesNoKey
{
    float time = 0;
    bool value = false;
};

struct YesNoTrack
{
    std::optional<bool> fixed;
    std::vector<YesNoKey> keys;
    bool missesNothing = false; // For a Player: ask as Animation::YesNoSeen does, not as YesNoAt.
};

struct PathTrack
{
    Channel<Vec3> curve;  // Its moments only say which key comes first.
    Channel<float> share; // Which share of the length of the curve has been covered.
    int followAxis = 0;   // Which axis points along the curve: 0 is x, 1 is y, 2 is z.
};

// The place, turn and size of a bone; a number; a point or a colour; yes or no; a way along a curve.
using Track = std::variant<PoseTrack, Channel<float>, Channel<Vec3>, YesNoTrack, PathTrack>;

// What a track steers. The part only compares these names, without regard to capitals.
struct Target
{
    std::string node; // For a bone this is all.
    std::string property, controller, which, part;
};

struct TrackData
{
    Track values;
    Target target;
    std::uint8_t priority = 0; // 0 to 127, or 255 for the one that is given at the start.
};

struct TextKey
{
    float time = 0;
    std::string text;
};

struct AnimationData
{
    std::string name;
    float begin = 0, end = 0; // In seconds.
    float speed = 1;
    bool loops = false; // At the end it starts again; otherwise it stays there.
    std::string root;   // The bone that moves the whole thing through the world, such as `Bip01`.
    std::vector<TextKey> textKeys;
    std::vector<TrackData> tracks;
};
} // namespace septim::animation

#endif
