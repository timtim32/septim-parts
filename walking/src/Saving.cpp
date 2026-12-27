// Somebody as bytes, exactly.
#include "septim/common/Bytes.h"
#include "septim/walking/Person.h"

namespace septim
{
namespace walking
{
namespace
{
constexpr std::uint32_t MARK = 0x4b4c4157; // "WALK"
constexpr std::uint32_t VERSION = 2;       // Goes up with each change of the lists below.

template <class Way> void One(Way& way, const Vec& v)
{
    way(v.x);
    way(v.y);
    way(v.z);
}
void One(common::Reads& way, Vec& v)
{
    way(v.x);
    way(v.y);
    way(v.z);
}
void One(common::Writes& way, const JPH::BodyID& id) { way(id.GetIndexAndSequenceNumber()); }
void One(common::Reads& way, JPH::BodyID& id)
{
    std::uint32_t value = 0;
    way(value);
    // Of a number that Jolt never gives only the nobody is let through.
    id = value == JPH::BodyID::cInvalidBodyID || (value & JPH::BodyID::cBroadPhaseBit) != 0 ? JPH::BodyID()
                                                                                            : JPH::BodyID(value);
}
void One(common::Writes& way, const JPH::SubShapeID& id) { way(id.GetValue()); }
void One(common::Reads& way, JPH::SubShapeID& id)
{
    JPH::SubShapeID::Type value = 0;
    way(value);
    id.SetValue(value);
}

// His shape and rules, which have to be the same.
template <class Way, class Its> void Limits(Way& way, Its& his)
{
    auto& shape = his.shape;
    for (auto* one : {&shape.radius, &shape.ahead, &shape.feet, &shape.height, &shape.head, &shape.step, &shape.tip,
                      &shape.steepness, &shape.slope, &shape.sink, &shape.swims, &his.settle, &his.creep})
        way(*one);
    way(his.leans);
}
} // namespace

// Written once, for both ways: whoever gives him something new to keep adds it here. The shapes of Jolt are made anew.
struct Person::Kept
{
    template <class Way, class Lines> static void All(Way& way, Lines& lines)
    {
        way.Each(lines,
                 [&](auto& line)
                 {
                     One(way, line.way);
                     way(line.from);
                     way(line.to);
                     way(line.next);
                 });
    }

    template <class Way, class His> static void All(Way& way, His& his, int)
    {
        auto& out = his.outcome;
        One(way, out.place);
        One(way, out.speed);
        way(out.heading);
        way(out.state);
        way(out.swims);
        way(out.mayJump);
        way(out.airTime);
        way(out.hardTime);
        One(way, out.standsOn);
        One(way, out.standsOnPart);
        One(way, out.pushes);
        One(way, out.push);
        way(out.lean);
        way(out.goesBack);

        One(way, his.feet);
        One(way, his.speed);
        One(way, his.support.body);
        One(way, his.support.part);
        One(way, his.support.normal);
        way(his.support.edge);
        way(his.support.steep);
        way(his.support.climbs);
        way(his.support.touches);
        One(way, his.support.slips);
        way(his.onGround);
        One(way, his.carriedAt);
        way(his.steer);
        way(his.airTime);
        way(his.hardTime);
        way(his.inWater);
        way(his.afloat);
        way(his.stairs);
        One(way, his.stair);
        One(way, his.stairAhead);
        One(way, his.stood);
        One(way, his.wentOn[0]);
        One(way, his.wentOn[1]);
        way(his.held);
        way(his.returns);
        way(his.toGo);
        way(his.forces);
        way(his.isNew);
        way(his.inside);
        way(his.wayOut.looks);
        way(his.wayOut.wasSetDown);
        way(his.wayOut.round);
        All(way, his.wayOut.second);
        All(way, his.wayOut.last);
        All(way, his.wayOut.left);
        way(his.leaps);
        way(his.wedged);
        way(his.carried);
        One(way, his.knock);
        way(his.knockTime);
        way(his.knockLeft);
        way(his.blocked);
        way(his.through);
        way(his.slide.now);
        One(way, his.slide.way);
        One(way, his.slide.from);
        way(his.slide.far);
        way(his.slide.whole);
        way(his.slide.time);
        way(his.slide.looked);
        One(way, his.stays);
        way(his.staysFor);
        way(his.heading);
        way(his.reaches);
        way(his.cannotTurn);
        One(way, his.waitsAt);
        way(his.waits);
        way(his.drawn);
        way(his.drawsIn);
    }
};

void Person::Save(std::vector<std::uint8_t>& bytes) const
{
    common::Begin(bytes, MARK, VERSION);
    common::Writes put(bytes);
    Limits(put, settings);
    Kept::All(put, *this, 0);
    One(put, Vec{onBody.GetX(), onBody.GetY(), onBody.GetZ()});
    common::Seal(bytes);
}

bool Person::Restore(const std::uint8_t* bytes, std::size_t size, std::string* wrong)
{
    std::string why = common::Broken(bytes, size, MARK, VERSION, "somebody who walks");
    if (why.empty())
    {
        common::Bytes mine, its;
        common::Writes put(mine), puts(its);
        Limits(put, settings);
        common::Reads take(bytes + common::HEAD, size - common::HEAD);
        Settings rules;
        Limits(take, rules);
        Limits(puts, rules);
        Person other(settings);
        Vec on;
        Kept::All(take, other, 0);
        One(take, on);
        if (take.Failed() || take.Left() != 0)
            why = "somebody who walks, but damaged";
        else if (mine != its)
            why = "somebody of another shape, or with other rules";
        else
        {
            other.onBody = JPH::Vec3(on.x, on.y, on.z);
            *this = other;
        }
    }
    if (wrong != nullptr)
        *wrong = why;
    return why.empty();
}
} // namespace walking
} // namespace septim
