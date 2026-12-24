// Chains, hinges, slides and a made-up dead man.
#include "Places.h"

#include <random>

using namespace places;

namespace
{
constexpr float PI = 3.14159265f;

Vec Rotate(const Turn& t, const Vec& v)
{
    const Vec u = {t.x, t.y, t.z};
    const auto cross = [](const Vec& a, const Vec& b)
    { return Vec{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; };
    const Vec once = cross(u, v), twice = cross(u, once);
    return {v.x + 2 * (t.w * once.x + twice.x), v.y + 2 * (t.w * once.y + twice.y), v.z + 2 * (t.w * once.z + twice.z)};
}

Vec InWorld(const World& world, BodyId body, const Vec& at)
{
    if (!body)
        return at;
    const Place place = world.Read(body).place;
    const Vec turned = Rotate(place.turn, at);
    return {place.at.x + turned.x, place.at.y + turned.y, place.at.z + turned.z};
}

// How far the two points of a joint are from each other.
float Gap(const World& world, const Joint& joint)
{
    return Length(Less(InWorld(world, joint.one, joint.its.at), InWorld(world, joint.other, joint.others.at)));
}

float Angle(const Vec& a, const Vec& b)
{
    return std::acos(std::clamp((a.x * b.x + a.y * b.y + a.z * b.z) / (Length(a) * Length(b)), -1.0f, 1.0f));
}

Piece Bone(Vec from, Vec to, float radius)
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
Man MakeMan(World& world, const Place& place, bool soft = true)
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
} // namespace

TEST_CASE("a pendulum swings, holds its point and keeps its height")
{
    World world;
    Body body = Thing({Box({2, 2, 2})}, {50, 0, 200});
    body.damping = body.spinDamping = 0;
    const BodyId id = world.Add(body);
    Joint joint;
    joint.one = id;
    joint.its.at = {-50, 0, 0};
    joint.others.at = {0, 0, 200};
    const JointId tied = world.AddJoint(joint);
    CHECK(static_cast<bool>(tied));
    float left = 0, gap = 0;
    Steps(world, 120,
          [&]
          {
              left = std::min(left, world.Read(id).place.at.x);
              gap = std::max(gap, Gap(world, joint));
          });
    CHECK(left < -45 && left > -51);
    CHECK(gap < 0.5f);
    CHECK(world.RemoveJoint(tied));
    CHECK(!world.RemoveJoint(tied));
    Steps(world, 120);
    CHECK(world.Read(id).place.at.z < 0);
}

TEST_CASE("a hinge turns between its two angles, and friction brakes it")
{
    const auto fall = [](float low, float friction, float swing)
    {
        World world;
        Body body = Thing({Box({20, 2, 2})}, {20, 0, 0});
        body.damping = body.spinDamping = 1;
        const BodyId id = world.Add(body);
        Joint joint;
        joint.kind = Joint::Kind::Hinge;
        joint.one = id;
        joint.its = {{-20, 0, 0}, {0, 1, 0}, {1, 0, 0}};
        joint.others = {{0, 0, 0}, {0, 1, 0}, {1, 0, 0}};
        joint.low = low;
        joint.high = swing;
        joint.friction = friction;
        CHECK(static_cast<bool>(world.AddJoint(joint)));
        Steps(world, 600);
        CHECK(Gap(world, joint) < 0.2f);
        const Vec x = Rotate(world.Read(id).place.turn, {1, 0, 0});
        CHECK(std::abs(x.y) < 0.01f);
        return std::atan2(-x.z, x.x); // Down is above 0: that is how it turns about y.
    };
    CHECK(std::abs(fall(-0.5f, 0, 0.5f) - 0.5f) < 0.03f);
    CHECK(std::abs(fall(-0.5f, 0, 3) - PI / 2) < 0.1f);
    CHECK(std::abs(fall(-0.5f, 50000, 3)) < 0.01f); // Its weight pulls with 515 times 20.
}

TEST_CASE("a limb opens, leans and turns as far as it may")
{
    // It hangs in the world without weight, and is turned hard to each side in turn.
    struct Case
    {
        Vec spin;
        float cone, leanLow, leanHigh, low, high, angle;
    };
    const Case cases[] = {
        {{0, 0, 4}, 0.6f, -2, 2, -3, 3, 0.6f},     // The cone, to the side of `across`,
        {{0, 4, 0}, 0.6f, -2, 2, -3, 3, 0.6f},     // and square to it, where the lean does nothing.
        {{0, 0, 4}, 2, -0.7f, 0.3f, -3, 3, 0.3f},  // Towards `across`,
        {{0, 0, -4}, 2, -0.7f, 0.3f, -3, 3, 0.7f}, // and away from it.
        {{4, 0, 0}, 2, -2, 2, -0.2f, 0.5f, 0.5f},  // About its length.
        {{-4, 0, 0}, 2, -2, 2, -0.2f, 0.5f, 0.2f},
    };
    for (const Case& one : cases)
    {
        Settings settings;
        settings.gravity = {};
        World world(settings);
        Piece ball;
        ball.kind = Piece::Kind::Sphere;
        ball.radius = 5;
        Body body = Thing({ball}, {});
        body.damping = body.spinDamping = 0;
        const BodyId id = world.Add(body);
        Joint joint;
        joint.kind = Joint::Kind::Limb;
        joint.one = id;
        joint.cone = one.cone;
        joint.leanLow = one.leanLow;
        joint.leanHigh = one.leanHigh;
        joint.low = one.low;
        joint.high = one.high;
        CHECK(static_cast<bool>(world.AddJoint(joint)));
        CHECK(world.SetSpeed(id, {}, one.spin));
        float most = 0;
        Steps(world, 60,
              [&]
              {
                  const Turn turn = world.Read(id).place.turn;
                  const Vec axis = std::abs(one.spin.x) > 0 ? Vec{0, 1, 0} : Vec{1, 0, 0};
                  most = std::max(most, Angle(Rotate(turn, axis), axis));
              });
        CHECK(most > one.angle - 0.02f);
        CHECK(most < one.angle + 0.1f);
    }
}

TEST_CASE("a slide, a rope and a fixed joint")
{
    World world;
    Joint slide;
    slide.kind = Joint::Kind::Slide;
    slide.one = world.Add(Thing({Box({5, 5, 5})}, {0, 0, 0}));
    slide.its = slide.others = {{}, {0, 0, 1}, {1, 0, 0}};
    slide.low = -30;
    slide.high = 10;
    CHECK(static_cast<bool>(world.AddJoint(slide)));
    CHECK(world.AddSpeed(slide.one, {50, 0, 0}, {3, 0, 0}));

    Joint rope;
    rope.kind = Joint::Kind::Distance;
    rope.one = world.Add(Thing({Box({5, 5, 5})}, {140, 0, 0}));
    rope.others.at = {100, 0, 0};
    rope.distance = 40;
    CHECK(static_cast<bool>(world.AddJoint(rope)));

    Joint fixed;
    fixed.kind = Joint::Kind::Fixed;
    fixed.one = world.Add(Thing({Box({5, 5, 5})}, {200, 0, 0}));
    fixed.others.at = {200, 0, 0};
    CHECK(static_cast<bool>(world.AddJoint(fixed)));

    float off = 0;
    Steps(world, 180, [&] { off = std::max(off, std::abs(Gap(world, rope) - 40)); });
    const Place slid = world.Read(slide.one).place;
    CHECK(std::abs(slid.at.z + 30) < 0.3f);
    CHECK(std::abs(slid.at.x) < 0.1f && std::abs(slid.turn.x) < 0.01f);
    CHECK(off < 0.5f);
    CHECK(Length(Less(world.Read(fixed.one).place.at, {200, 0, 0})) < 0.1f);
}

TEST_CASE("a chain holds together in the wind, also with something heavy at its end")
{
    for (const float weight : {1.0f, 40.0f})
    {
        World world;
        std::vector<Joint> chain;
        BodyId above;
        for (int i = 0; i < 12; ++i)
        {
            const float z = 500 - 10 * static_cast<float>(i);
            Joint joint;
            joint.one = world.Add(Thing({Bone({0, 0, -8}, {0, 0, -2}, 1)}, {0, 0, z}, i == 11 ? weight : 1));
            joint.other = above;
            joint.others.at = above ? Vec{0, 0, -10} : Vec{0, 0, z};
            CHECK(static_cast<bool>(world.AddJoint(joint)));
            chain.push_back(joint);
            above = joint.one;
        }
        std::mt19937 random(3);
        std::uniform_real_distribution<float> gust(-300, 900);
        float gap = 0;
        Steps(world, 1200,
              [&]
              {
                  for (const Joint& joint : chain)
                  {
                      gap = std::max(gap, Gap(world, joint));
                      CHECK(world.Blow(joint.one, {gust(random), gust(random) / 3, 0}));
                  }
              });
        CHECK(gap < 1);
        CHECK(world.Read(above).awake);
    }
}

TEST_CASE("a dead man falls, holds together, lies down and sleeps")
{
    World world;
    AddStill(world, Floor(400, 10));
    const Man man = MakeMan(world, {{0, 0, 3}, {}});
    for (const BodyId limb : man.limbs)
        CHECK(world.SetSpeed(limb, {60, 0, -25}, {}));
    float gap = 0;
    int asleep = 0;
    Steps(world, 600,
          [&]
          {
              for (const Joint& joint : man.joints)
                  gap = std::max(gap, Gap(world, joint));
              asleep += world.Read(man.limbs[0]).awake ? 0 : 1;
          });
    CHECK(gap < 3);
    CHECK(asleep > 200);
    for (const BodyId limb : man.limbs)
    {
        const State state = world.Read(limb);
        CHECK(!state.awake);
        CHECK(state.place.at.z > 0 && state.place.at.z < 40);
        CHECK(Length(state.place.at) < 250);
    }
}

TEST_CASE("a dead man drags along with the hand, and cannot be lifted")
{
    const struct
    {
        size_t limb;
        float weight;
    } cases[] = {{1, 20}, {2, 5}, {10, 7}}; // The chest, the head and a calf.
    for (const auto& its : cases)
    {
        World world;
        AddStill(world, Floor(400, 10));
        const Man man = MakeMan(world, {{0, 0, 3}, {}});
        CHECK_EQ(man.limbs.size(), static_cast<size_t>(11));
        Steps(world, 300);
        const BodyId held = man.limbs[its.limb];
        const Place before = world.Read(man.limbs[0]).place;
        Vec hand = world.Read(held).place.at;
        Grip grip;
        grip.most = 32000 / its.weight; // He weighs 93, and gravity is 515.
        CHECK(world.Hold(held, grip, hand));
        float gap = 0, lifted = 0;
        Steps(world, 120,
              [&]
              {
                  hand.y += 0.7f;
                  hand.z += 0.7f;
                  CHECK(world.MoveHold(held, hand));
                  float lowest = 1e9f; // Of both ends of each limb.
                  for (size_t i = 0; i < man.limbs.size(); ++i)
                  {
                      const Place place = world.Read(man.limbs[i]).place;
                      const float end = place.at.z + Rotate(place.turn, {man.lengths[i], 0, 0}).z;
                      lowest = std::min({lowest, place.at.z, end});
                  }
                  lifted = std::max(lifted, lowest);
                  for (const Joint& joint : man.joints)
                      gap = std::max(gap, Gap(world, joint));
              });
        CHECK(world.LetGo(held));
        Steps(world, 600);
        const float went = world.Read(man.limbs[0]).place.at.y - before.at.y;
        CHECK(went > 5 && went < 120);
        CHECK(lifted < 8); // Lying on the floor the ends of his limbs are 3 to 10 up.
        CHECK(gap < 3);
        for (const BodyId limb : man.limbs)
            CHECK(!world.Read(limb).awake);
    }
}

TEST_CASE("a dead man can be stiff, and limp again")
{
    World world;
    AddStill(world, Floor(400, 10));
    const Man man = MakeMan(world, {{0, 0, 60}, About({1, 0, 0}, 80)});
    const Place before = world.Read(man.limbs[0]).place, hand = world.Read(man.limbs[4]).place;
    const float apart = Far(before, hand);
    std::vector<JointId> joints;
    for (std::uint32_t i = 1; i <= man.joints.size(); ++i)
    {
        joints.push_back({i});
        CHECK(world.Lock({i}, true));
        CHECK(world.Lock({i}, true));
    }
    Steps(world, 180);
    CHECK(std::abs(Far(world.Read(man.limbs[0]).place, world.Read(man.limbs[4]).place) - apart) < 2);
    for (const JointId joint : joints)
        CHECK(world.Lock(joint, false));
    CHECK(world.Read(man.limbs[0]).awake);
    Steps(world, 300);
    for (const BodyId limb : man.limbs)
        CHECK(!world.Read(limb).awake);
    CHECK(!world.Lock({9999}, true));
}

TEST_CASE("200 dead men thrown about do not blow up, fall through or come apart")
{
    std::mt19937 random(11);
    const auto in = [&](float low, float high) { return std::uniform_real_distribution<float>(low, high)(random); };
    World world;
    AddStill(world, Floor(4000, 40));
    std::vector<Man> men;
    for (int i = 0; i < 200; ++i)
    {
        const Vec at = {static_cast<float>(i % 15 - 7) * 400, static_cast<float>(i / 15 - 6) * 400, in(150, 300)};
        men.push_back(MakeMan(world, {at, About({in(-1, 1), in(-1, 1), in(-1, 1)}, in(0, 360))}, i % 2 == 0));
        const Vec speed = {in(-600, 600), in(-600, 600), in(-600, 300)};
        for (const BodyId limb : men.back().limbs)
            CHECK(world.SetSpeed(limb, speed, {in(-10, 10), in(-10, 10), in(-10, 10)}));
    }
    float fastest = 0;
    int step = 0;
    Steps(world, 480,
          [&]
          {
              if (++step > 60)
                  for (const State& state : world.Moved())
                      fastest = std::max(fastest, Length(state.speed));
          });
    CHECK(fastest < 2500);
    float lowest = 100, gap = 0;
    int awake = 0;
    for (const Man& man : men)
    {
        for (const Joint& joint : man.joints)
            gap = std::max(gap, Gap(world, joint));
        for (const BodyId limb : man.limbs)
        {
            lowest = std::min(lowest, world.Read(limb).place.at.z);
            awake += world.Read(limb).awake ? 1 : 0;
        }
    }
    CHECK(lowest > 0);
    CHECK(gap < 1.5f);
    CHECK(awake < 100); // Of 1,800 limbs.
}

TEST_CASE("joints go with their bodies, stand still with them, and grow with them")
{
    World world;
    Joint joint;
    joint.one = world.Add(Thing({Box({5, 5, 5})}, {0, 0, -30}));
    joint.other = world.Add(Thing({Box({5, 5, 5})}, {0, 0, 0}));
    joint.its.at = {0, 0, 15};
    joint.others.at = {0, 0, -15};
    Joint nail;
    nail.one = joint.other;
    CHECK(static_cast<bool>(world.AddJoint(nail)));
    const JointId tied = world.AddJoint(joint);
    CHECK(world.TakeOut(joint.one));
    Steps(world, 60);
    CHECK(std::abs(world.Read(joint.one).place.at.z + 30) < 0.01f);
    CHECK(world.PutBack(joint.one));
    CHECK(world.Wake(joint.one));
    Steps(world, 60);
    CHECK(std::abs(world.Read(joint.one).place.at.z + 30) < 0.3f);

    CHECK(world.SetSize(joint.one, 2));
    CHECK(world.SetSize(joint.other, 2));
    Steps(world, 240);
    CHECK(std::abs(world.Read(joint.one).place.at.z + 60) < 1);

    world.Remove(joint.other);
    CHECK(!world.RemoveJoint(tied));
    Steps(world, 60);
    CHECK(world.Read(joint.one).place.at.z < -200);
}

TEST_CASE("a joint that cannot be is refused")
{
    World world;
    const BodyId one = world.Add(Thing({Box({5, 5, 5})}, {0, 0, 0}));
    const BodyId wall = AddStill(world, Box({5, 5, 5}), {50, 0, 0});
    std::string wrong;
    const auto refused = [&](const std::function<void(Joint&)>& change)
    {
        Joint joint;
        joint.kind = Joint::Kind::Hinge;
        joint.one = one;
        change(joint);
        wrong.clear();
        return !world.AddJoint(joint, &wrong) && !wrong.empty();
    };
    CHECK(refused([](Joint& joint) { joint.one = BodyId(); }));
    CHECK(refused([&](Joint& joint) { joint.other = one; }));
    CHECK(refused([&](Joint& joint) { joint.one = wall; }));
    CHECK(refused([](Joint& joint) { joint.other = BodyId{12345}; }));
    CHECK(refused([](Joint& joint) { joint.its.at.x = BAD; }));
    CHECK(refused([](Joint& joint) { joint.its.along = {}; }));
    CHECK(refused([](Joint& joint) { joint.its.across = {1, 0.1f, 0}; }));
    CHECK(refused([](Joint& joint) { joint.low = 2, joint.high = 1; }));
    CHECK(refused([](Joint& joint) { joint.cone = BAD; }));
    CHECK(refused([](Joint& joint) { joint.friction = -1; }));
    CHECK(refused([](Joint& joint) { joint.swings = 0; }));
    CHECK(!refused([&](Joint& joint) { joint.other = wall; }));
}
