// Chains, hinges, slides and a made-up dead man.
#include "Man.h"

#include <random>

using namespace places;

namespace
{
constexpr float PI = 3.14159265f;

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

TEST_CASE("something heavy does not push a limb all the way over")
{
    // It stands up on the world, and may open 10 degrees. Something 20 times as heavy flies off with its end.
    World world;
    Body thin = Thing({Bone({2, 0, 0}, {12, 0, 0}, 2)}, {0, 0, 100}, 10), heavy = Thing({Box({5, 5, 5})}, {}, 200);
    thin.place.turn = About({0, 1, 0}, -80);
    const Vec end = Rotate(thin.place.turn, {14, 0, 0});
    heavy.place.at = {end.x, end.y, 100 + end.z};
    heavy.speed = {100, 0, 0};
    heavy.awake = true;
    Joint foot, top;
    foot.kind = Joint::Kind::Limb;
    foot.one = world.Add(thin);
    foot.others = {{0, 0, 100}, {0, 0, 1}, {0, 1, 0}};
    foot.cone = 0.17f;
    foot.friction = 500;
    top.one = world.Add(heavy);
    top.other = foot.one;
    top.others.at = {14, 0, 0};
    CHECK(static_cast<bool>(world.AddJoint(foot)));
    CHECK(static_cast<bool>(world.AddJoint(top)));
    float most = 0;
    const auto open = [&] { return Angle(Rotate(world.Read(foot.one).place.turn, {1, 0, 0}), {0, 0, 1}); };
    Steps(world, 300, [&] { most = std::max(most, open()); });
    CHECK(most < 1.2f);
    CHECK(open() < 0.8f);
}

TEST_CASE("the neck of a dead animal does not fold over, and comes back when it was folded")
{
    // A heavy trunk that falls with its nose down on a thin neck, which hardly bends.
    std::mt19937 random(7);
    const auto some = [&](float most) { return most * std::uniform_real_distribution<float>(-1, 1)(random); };
    for (const float folded : {0.0f, 100.0f, 170.0f})
        for (int go = 0; go < 20; ++go)
        {
            World world;
            AddStill(world, Floor(400, 10));
            const auto limb = [&](Vec at, Turn turn, float length, float radius, float weight)
            {
                Body body = Thing({Bone({radius, 0, 0}, {length - radius, 0, 0}, radius)}, {}, weight);
                body.place = {at, turn};
                body.speed = {some(8), some(8), some(8)};
                body.spin = {some(0.2f), some(0.2f), some(0.2f)};
                body.rounds = 4;
                body.rest.seconds = 0.5f;
                body.rest.way = 3;
                return world.Add(body);
            };
            const float down = 40 + some(20);
            const Vec ahead = Rotate(About({0, 1, 0}, down), {1, 0, 0});
            const Vec chest = {0, 0, 70};
            Body trunk = Thing({Box({25, 14, 9})}, {-25 * ahead.x, 0, 70 - 25 * ahead.z}, 200);
            trunk.place.turn = About({0, 1, 0}, down);
            BodyId last = world.Add(trunk);
            std::vector<Joint> neck;
            std::vector<BodyId> all = {last};
            Vec at = chest;
            float turn = down - 30, before = 25; // From the middle of the trunk, and then along each limb.
            for (const float length : {14.0f, 9.0f, 9.0f, 14.0f})
            {
                if (neck.size() == 1)
                    turn += folded;
                const float radius = neck.size() == 3 ? 5.0f : 2.0f;
                const BodyId next = limb(at, About({0, 1, 0}, turn), length, radius, neck.size() == 0 ? 30.0f : 15.0f);
                Joint joint;
                joint.kind = Joint::Kind::Limb;
                joint.one = next;
                joint.other = last;
                joint.others.at = {before, 0, 0};
                joint.others.along = neck.empty() ? Rotate(About({0, 1, 0}, -30), {1, 0, 0}) : Vec{1, 0, 0};
                joint.cone = 0.17f;
                joint.leanLow = joint.low = -0.01f;
                joint.leanHigh = joint.high = 0.01f;
                joint.friction = 500;
                CHECK(static_cast<bool>(world.AddJoint(joint)));
                neck.push_back(joint);
                all.push_back(next);
                const Vec on = Rotate(About({0, 1, 0}, turn), {length, 0, 0});
                at = {at.x + on.x, at.y + on.y, at.z + on.z};
                before = length;
                last = next;
            }
            const auto open = [&](const Joint& joint)
            {
                return Angle(Rotate(world.Read(joint.one).place.turn, joint.its.along),
                             Rotate(world.Read(joint.other).place.turn, joint.others.along));
            };
            float most = 0;
            Steps(world, 8 * 60,
                  [&]
                  {
                      for (const Joint& joint : neck)
                          most = std::max(most, open(joint));
                  });
            CHECK(most < std::max(1.4f, folded * PI / 180));
            for (const Joint& joint : neck)
                CHECK(open(joint) < 0.8f);
            for (const BodyId id : all)
                CHECK(!world.Read(id).awake);
        }
}

TEST_CASE("a sword at the hip of somebody dead lies still with them")
{
    int fast = 0;
    for (int run = 0; run < 24; ++run)
    {
        World world;
        AddStill(world, Box({900, 900, 10}), {0, 0, -10});
        const Man man = MakeMan(world, {{0, 0, 10}, About({0, 0, 1}, static_cast<float>(run) * 15)});
        Joint joint;
        joint.kind = Joint::Kind::Limb;
        joint.others = {{0, 16, 0}, {0, 1, 0}, {0, 0, 1}};
        joint.its = {{25, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        joint.other = man.limbs[0];
        const Place hip = world.Read(joint.other).place;
        const Vec aside = Rotate(hip.turn, {-25, 16, 0});
        Body sword = Thing({Box({33, 1, 0.2f})}, {}, 15);
        sword.place = {{hip.at.x + aside.x, hip.at.y + aside.y, hip.at.z + aside.z}, hip.turn};
        sword.rounds = 4;
        sword.rest.seconds = 0.5f;
        sword.rest.way = 3;
        joint.one = world.Add(sword);
        joint.cone = 0.08f;
        joint.leanLow = -0.09f;
        joint.leanHigh = 0.03f;
        joint.low = joint.high = 0;
        joint.friction = 40 * 49;
        CHECK(static_cast<bool>(world.AddJoint(joint)));
        for (const BodyId limb : man.limbs)
            world.SetSpeed(limb, {300, 0, 300}, {});
        Steps(world, 60);
        Steps(world, 240, [&] { fast += Length(world.Read(joint.one).spin) > 20; });
    }
    CHECK(fast < 60); // Of 5,760. It was 433.
}

TEST_CASE("a sword that comes loose from a joint turns as if it never hung there")
{
    Vec ends[2];
    for (const bool tied : {false, true})
    {
        World world;
        Body sword = Thing({Box({33, 1, 0.2f})}, {0, 0, 100}, 15);
        sword.damping = sword.spinDamping = 0;
        Joint joint;
        joint.kind = Joint::Kind::Limb;
        joint.one = world.Add(sword);
        joint.others.at = sword.place.at;
        if (tied)
        {
            const JointId hangs = world.AddJoint(joint);
            CHECK(world.SetSize(joint.one, 2) && world.RemoveJoint(hangs) && world.SetSize(joint.one, 1));
        }
        CHECK(world.Push(joint.one, {0, 0, 30}, {0, 1, 100}));
        ends[tied] = world.Read(joint.one).spin;
    }
    CHECK(Length(ends[0]) > 0.1f);
    CHECK(Length(Less(ends[0], ends[1])) < 1e-3f * Length(ends[0]));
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
        const float went = world.Read(man.limbs[0]).place.at.y - before.at.y;
        CHECK(went > 5 && went < 100); // The hand went 84.
        CHECK(world.LetGo(held));
        Steps(world, 600);
        CHECK(lifted < 8); // Lying on the floor the ends of his limbs are 3 to 10 up.
        CHECK(gap < 2);    // In 108 ways of dragging it was 1.4 at most.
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
