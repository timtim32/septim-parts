// A made-up dead man.
#ifndef SEPTIM_BODIES_TESTS_MAN_H
#define SEPTIM_BODIES_TESTS_MAN_H

#include "Places.h"

namespace places
{
inline Vec Rotate(const Turn& t, const Vec& v)
{
    const Vec u = {t.x, t.y, t.z};
    const auto cross = [](const Vec& a, const Vec& b)
    { return Vec{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; };
    const Vec once = cross(u, v), twice = cross(u, once);
    return {v.x + 2 * (t.w * once.x + twice.x), v.y + 2 * (t.w * once.y + twice.y), v.z + 2 * (t.w * once.z + twice.z)};
}

inline Piece Bone(Vec from, Vec to, float radius)
{
    Piece piece;
    piece.kind = Piece::Kind::Capsule;
    piece.ends[0] = from;
    piece.ends[1] = to;
    piece.radius = radius;
    return piece;
}

struct Man
{
    std::vector<BodyId> limbs;
    std::vector<float> lengths;
    std::vector<Joint> joints;
};

// Standing: a trunk of two, a head, arms and legs of two each. Each limb begins at its joint, and its length is its x.
inline Man MakeMan(World& world, const Place& place, bool soft = true)
{
    Man man;
    const Turn up = About({0, 1, 0}, -90), down = About({0, 1, 0}, 90);
    const auto limb = [&](Vec at, Turn turn, float length, float radius, float weight)
    {
        Body body = Thing({Bone({radius, 0, 0}, {length - radius, 0, 0}, radius)}, {}, weight);
        const Vec moved = Rotate(place.turn, at);
        body.place.at = {place.at.x + moved.x, place.at.y + moved.y, place.at.z + moved.z};
        const Turn& a = place.turn;
        body.place.turn = {a.w * turn.x + a.x * turn.w + a.y * turn.z - a.z * turn.y,
                           a.w * turn.y - a.x * turn.z + a.y * turn.w + a.z * turn.x,
                           a.w * turn.z + a.x * turn.y - a.y * turn.x + a.z * turn.w,
                           a.w * turn.w - a.x * turn.x - a.y * turn.y - a.z * turn.z};
        body.rounds = 4;
        body.rest.seconds = 0.5f;
        body.rest.way = 3;
        man.limbs.push_back(world.Add(body));
        man.lengths.push_back(length);
        return man.limbs.back();
    };
    const auto tie = [&](Joint::Kind kind, BodyId one, BodyId other, Vec at, Vec along)
    {
        Joint joint;
        joint.kind = kind;
        joint.one = one;
        joint.other = other;
        joint.others.at = at;
        if (kind == Joint::Kind::Hinge)
        {
            joint.its = {{}, {0, 1, 0}, {1, 0, 0}};
            joint.others = {at, {0, 1, 0}, {1, 0, 0}};
            joint.low = 0;
            joint.high = 2.1f;
        }
        else
        {
            joint.others.along = along;
            joint.cone = 0.8f;
            joint.low = -0.3f;
            joint.high = 0.3f;
        }
        joint.friction = 500;
        if (!soft)
            joint.most = 1e6f;
        CHECK(static_cast<bool>(world.AddJoint(joint)));
        man.joints.push_back(joint);
    };
    const BodyId belly = limb({0, 0, 64}, up, 24, 9, 20), chest = limb({0, 0, 88}, up, 26, 10, 20);
    tie(Joint::Kind::Limb, chest, belly, {24, 0, 0}, {1, 0, 0});
    tie(Joint::Kind::Limb, limb({0, 0, 114}, up, 16, 7, 5), chest, {26, 0, 0}, {1, 0, 0});
    for (const float side : {-1.0f, 1.0f})
    {
        const BodyId arm = limb({0, side * 14, 112}, down, 22, 4, 4);
        tie(Joint::Kind::Limb, arm, chest, {24, side * 14, 0}, {-1, 0, 0});
        tie(Joint::Kind::Hinge, limb({0, side * 14, 90}, down, 22, 3.5f, 3), arm, {22, 0, 0}, {});
        const BodyId thigh = limb({0, side * 7, 64}, down, 30, 6, 10);
        tie(Joint::Kind::Limb, thigh, belly, {0, side * 7, 0}, {-1, 0, 0});
        tie(Joint::Kind::Hinge, limb({0, side * 7, 34}, down, 32, 5, 7), thigh, {30, 0, 0}, {});
    }
    return man;
}
} // namespace places

#endif
