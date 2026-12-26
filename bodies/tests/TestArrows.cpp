// Arrows: the questions while they fly, how they stick, and what they do when they bounce off.
#include "Man.h"
#include "Places.h"

#include <random>

using namespace places;

namespace
{
constexpr float BALL = 0.7f, TIP = 23; // The tip is so far before its middle.

// As the file of the game has it: long, light and thin, along y.
Body Arrow(Vec at, Turn turn = Turn())
{
    Piece stick;
    stick.half = {1.75f, 22.9f, 0.25f};
    stick.rounding = 0.7f;
    Body body = Thing({stick}, at, 0.5f);
    body.place.turn = turn;
    const float along = 0.523f, across = 359;
    body.inertia[0] = body.inertia[8] = across;
    body.inertia[4] = along;
    body.topSpeed = 1750;
    return body;
}

bool Near(float value, float right, double most) { return std::abs(value - right) <= most; }

Shape Ball()
{
    Piece ball;
    ball.kind = Piece::Kind::Sphere;
    ball.radius = BALL;
    return Shape::Make({ball}, Shape::For::Loose);
}

Vec Plus(Vec a, Vec b, float times = 1) { return {a.x + b.x * times, a.y + b.y * times, a.z + b.z * times}; }
float Dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec Cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
Vec Rotated(const Turn& t, Vec v)
{
    const Vec axis{t.x, t.y, t.z}, once = Plus(Cross(axis, v), v, t.w);
    return Plus(v, Cross(axis, once), 2);
}
// The point of the world as the body has it.
Vec Inside(const Place& place, Vec at)
{
    return Rotated({-place.turn.x, -place.turn.y, -place.turn.z, place.turn.w}, Less(at, place.at));
}

// Along the way, which has a length of 1, and turned about itself.
Turn Along(Vec way, float degrees)
{
    // From y to the way.
    Turn to{way.z, 0, -way.x, 1 + way.y};
    const float size = std::sqrt(to.x * to.x + to.z * to.z + to.w * to.w);
    if (size < 1e-3f)
        return About({0, 0, 1}, 180);
    to = {to.x / size, 0, to.z / size, to.w / size};
    const Turn own = About({0, 1, 0}, degrees);
    return {to.w * own.x + to.x * own.w + to.y * own.z - to.z * own.y,
            to.w * own.y - to.x * own.z + to.y * own.w + to.z * own.x,
            to.w * own.z + to.x * own.y - to.y * own.x + to.z * own.w,
            to.w * own.w - to.x * own.x - to.y * own.y - to.z * own.z};
}

struct Random
{
    std::mt19937 engine;
    explicit Random(unsigned seed) : engine(seed) {}
    float operator()(float low, float high)
    {
        return low + (high - low) * static_cast<float>(engine() % 100001) / 100000;
    }
    Vec Way()
    {
        for (;;)
        {
            const Vec v{(*this)(-1, 1), (*this)(-1, 1), (*this)(-1, 1)};
            const float far = Length(v);
            if (far > 0.1f && far <= 1)
                return {v.x / far, v.y / far, v.z / far};
        }
    }
};

class Only final : public Choice
{
public:
    explicit Only(std::uint32_t its) : layer(its) {}
    bool Sees(const Named& body) const override { return body.layer == layer; }

private:
    std::uint32_t layer;
};
} // namespace

TEST_CASE("the ball of an arrow misses nothing thin, however long a frame is")
{
    World world;
    std::vector<Vec> middles;
    std::vector<Turn> turns;
    Random any(5);
    // Wires, sheets, single triangles and arrows, 40 apart.
    for (int i = 0; i < 400; ++i)
    {
        const Vec at{static_cast<float>(i % 20) * 60, static_cast<float>(i / 20) * 60, 0};
        Body body;
        Piece piece;
        if (i % 4 == 0)
            piece.half = {0.05f, 12, 0.05f};
        else if (i % 4 == 1)
            piece.half = {12, 12, 0.05f};
        else if (i % 4 == 2)
        {
            piece.kind = Piece::Kind::Mesh;
            piece.points = {{-8, -8, 0}, {8, -8, 0}, {0, 12, 0}};
            piece.corners = {0, 1, 2};
        }
        if (i % 4 == 3)
            body = Arrow(at);
        else
            body.shape = Shape::Make({piece}, Shape::For::Still);
        body.awake = false;
        body.place = {at, Along(any.Way(), any(0, 360))};
        body.user = static_cast<std::uint64_t>(i);
        CHECK(static_cast<bool>(world.Add(body)));
        middles.push_back(at);
        turns.push_back(body.place.turn);
    }
    const Shape ball = Ball();
    int missed = 0, other = 0, off = 0;
    float furthest = 0;
    for (int shot = 0; shot < 40000; ++shot)
    {
        const size_t target = static_cast<size_t>(any(0, 399.9f));
        Vec way = any.Way();
        if (shot % 2 == 1) // Nearly along a sheet: there Jolt can take its edge for the nearest place.
        {
            const float about = any(0, 6.2831853f), lean = any(-0.12f, 0.12f), size = std::sqrt(1 + lean * lean);
            way = Rotated(turns[target], {std::cos(about) / size, std::sin(about) / size, lean / size});
        }
        const Vec aim = Plus(middles[target], any.Way(), any(0, 0.5f));
        const float before = any(26, 42); // Outside all of it.
        const Vec start = Plus(aim, way, -before);
        // One frame at 144, 60 and 30 pictures a second, and 5 of them.
        float came[3], steep[3];
        std::uint64_t who[3];
        const float frames[3] = {9, 21, 42};
        for (int i = 0; i < 3; ++i)
        {
            Found found;
            Vec from = start;
            float flown = 0;
            for (float gone = 0; gone < before + 20 && !found; gone += frames[i])
            {
                const Vec to = Plus(from, way, frames[i]);
                found = world.Sweep(ball, {from, Turn()}, to);
                flown = gone + frames[i] * found.share;
                from = to;
            }
            missed += found ? 0 : 1;
            came[i] = flown;
            steep[i] = std::abs(Dot(found.away, way));
            who[i] = found.who.user;
        }
        for (int i = 1; i < 3; ++i)
        {
            other += who[i] != who[0] ? 1 : 0;
            // Straight off the face, for along one that it grazes a hair is much.
            const float further = std::abs(came[i] - came[0]) * std::min(steep[i], steep[0]);
            off += further > 0.03f ? 1 : 0;
            furthest = std::max(furthest, further);
        }
    }
    CHECK_EQ(missed, 0);
    CHECK_EQ(other, 0);
    std::printf("the same shot at other frame rates: %.4f nearer to the face at most, %d off\n", furthest, off);
    CHECK(off <= 1); // Once in millions Jolt stops the ball half a unit too early.
    CHECK(furthest < 0.8f);
}

TEST_CASE("a ray against one body sees that body only")
{
    World world;
    const BodyId near = AddStill(world, Box({5, 5, 5}), {0, 0, 0});
    const BodyId far = AddStill(world, Box({5, 5, 5}), {0, 40, 0});
    const Found found = world.RayOn(far, {1, -128, 2}, {1, 512, 2});
    CHECK(found.who.body == far);
    CHECK(Near(found.point.y, 35, 1e-3));
    CHECK(Near(found.away.y, -1, 1e-5));
    CHECK(world.RayOn(near, {1, -128, 2}, {1, 512, 2}).who.body == near);
    CHECK(!world.RayOn(near, {9, -128, 2}, {9, 512, 2}));
    CHECK(!world.RayOn(near, {1, -128, 2}, {1, BAD, 2}));
    CHECK(!world.RayOn(BodyId(), {1, -128, 2}, {1, 512, 2}));
    world.TakeOut(near);
    CHECK(!world.RayOn(near, {1, -128, 2}, {1, 512, 2}));
}

TEST_CASE("the nearest limb to a point is found")
{
    World world;
    Body limb;
    Piece piece;
    piece.kind = Piece::Kind::Capsule;
    piece.radius = 4;
    piece.ends[0] = {0, 0, -10};
    piece.ends[1] = {0, 0, 10};
    limb.shape = Shape::Make({piece}, Shape::For::Still);
    limb.motion = Motion::Driven;
    limb.layer = 8;
    std::vector<BodyId> limbs;
    for (int i = 0; i < 6; ++i)
    {
        limb.place.at = {static_cast<float>(i) * 30, 0, 0};
        limbs.push_back(world.Add(limb));
    }
    AddStill(world, Floor(200, 4), {0, 0, -20});
    const Only choice(8);
    const Found found = world.Nearest({64, 20, 0}, 100, &choice);
    CHECK(found.who.body == limbs[2]);
    const float far = std::hypot(4.0f, 20.0f) - 4;
    CHECK(Near(found.share * 100, far, 1e-2));
    CHECK(Near(Length(Less(found.point, {64, 20, 0})), far, 1e-2));
    CHECK(Near(Length(found.away), 1, 1e-4));
    CHECK(found.away.y > 0.9f);
    CHECK(world.Nearest({64, 20, -19}, 100).who.layer == 0); // The floor is nearer.
    CHECK(Near(world.Nearest({30, 1, 0}, 100, &choice).share, 0, 1e-6));
    CHECK(world.Nearest({30, 1, 0}, 100, &choice).who.body == limbs[1]);
    CHECK(!world.Nearest({64, 20, 0}, 10, &choice));
    CHECK(!world.Nearest({64, BAD, 0}, 10, &choice));
    CHECK(!world.Nearest({64, 20, 0}, -1, &choice));
    // Against the smallest distance of the six.
    Random any(3);
    for (int i = 0; i < 500; ++i)
    {
        const Vec at{any(-60, 210), any(-60, 60), any(-60, 60)};
        float least = 1e9f;
        for (int k = 0; k < 6; ++k)
            least = std::min(
                least, Length({at.x - static_cast<float>(k) * 30, at.y, at.z - std::clamp(at.z, -10.0f, 10.0f)}) - 4);
        CHECK(Near(world.Nearest(at, 512, &choice).share * 512, std::max(least, 0.0f), 2e-2));
    }
}

TEST_CASE("an arrow in a bag that swings keeps its place in it, and does not push it")
{
    // The same bag twice, one with three arrows.
    World worlds[2];
    BodyId bags[2], arrows[3];
    for (int i = 0; i < 2; ++i)
    {
        Body bag = Thing({Box({9, 9, 24})}, {0, 0, -40}, 20);
        bag.middle = {0, 0, 0};
        bags[i] = worlds[i].Add(bag);
        Joint hook;
        hook.kind = Joint::Kind::Ball;
        hook.one = bags[i];
        hook.its.at = {0, 0, 40};
        hook.others.at = {0, 0, 0};
        CHECK(static_cast<bool>(worlds[i].AddJoint(hook)));
        CHECK(worlds[i].AddSpeed(bags[i], {90, 40, 0}, {0, 0, 2}));
    }
    World& world = worlds[0];
    Place held[3];
    for (int i = 0; i < 3; ++i)
    {
        Steps(world, 20);
        Steps(worlds[1], 20);
        const Place bag = world.Read(bags[0]).place;
        Body arrow = Arrow(Plus(bag.at, Rotated(bag.turn, {0, -20, static_cast<float>(i) * 8 - 8})), bag.turn);
        arrow.motion = Motion::Driven;
        arrow.awake = false;
        arrows[i] = world.Add(arrow);
        CHECK(world.Stick(arrows[i], bags[0]));
        CHECK(!world.Drive(arrows[i], bag));
        held[i] = {Inside(bag, arrow.place.at), Turn()};
    }
    float wrong = 0, between = 0;
    for (int step = 0; step < 300; ++step)
    {
        CHECK(world.Step());
        CHECK(worlds[1].Step());
        const State bag = world.Read(bags[0]);
        for (int i = 0; i < 3; ++i)
        {
            const State arrow = world.Read(arrows[i]);
            wrong = std::max(wrong, Length(Less(Inside(bag.place, arrow.place.at), held[i].at)));
            wrong = std::max(wrong, 20 * std::abs(1 - std::abs(arrow.place.turn.x * bag.place.turn.x +
                                                               arrow.place.turn.y * bag.place.turn.y +
                                                               arrow.place.turn.z * bag.place.turn.z +
                                                               arrow.place.turn.w * bag.place.turn.w)));
            const Place then = world.Between(bags[0], 0.4f), its = world.Between(arrows[i], 0.4f);
            between = std::max(between, Length(Less(Inside(then, its.at), held[i].at)));
            CHECK_EQ(arrow.awake, bag.awake);
            CHECK(!bag.awake || Told(world, arrows[i]));
        }
        // A look along the arrow finds it where it is now.
        const Vec tail = Plus(bag.place.at, Rotated(bag.place.turn, {0, -30, 0}));
        const Vec up = Rotated(bag.place.turn, {0, 0, 1});
        CHECK(world.Ray(Plus(tail, up, 4), Plus(tail, up, -4)).who.body == arrows[1]);
    }
    CHECK(wrong < 1e-3f);
    CHECK(between < 1e-3f);
    // The bag went as if there were none.
    CHECK(Far(world.Read(bags[0]).place, worlds[1].Read(bags[1]).place) < 1e-5f);
}

TEST_CASE("somebody falls dead with an arrow in him as he does without")
{
    // The game says that the arrow meets nothing, or that it meets everything: his own limbs it never does.
    struct Rules final : Meetings
    {
        bool arrows = false;
        bool MayMeet(const Named& one, const Named& other) const override
        {
            return arrows || (one.layer != 5 && other.layer != 5);
        }
    };
    Rules rules[3];
    rules[2].arrows = true;
    std::vector<Place> ends[3];
    for (int i = 0; i < 3; ++i)
    {
        Settings settings;
        settings.meetings = &rules[i];
        World world(settings);
        AddStill(world, Floor(400, 8));
        const Man man = MakeMan(world, {{0, 0, 14}, Turn()});
        const Place limb = world.Read(man.limbs[1]).place;
        Body its = Arrow(Plus(limb.at, {0, -16, 0}));
        its.motion = Motion::Driven;
        its.awake = false;
        its.layer = 5;
        const BodyId arrow = i > 0 ? world.Add(its) : BodyId();
        CHECK(i == 0 || world.Stick(arrow, man.limbs[1]));
        const Vec held = Inside(limb, its.place.at);
        CHECK(world.AddSpeed(man.limbs[1], {60, 90, 0}));
        float wrong = 0, fastest = 0;
        for (int step = 0; step < 600; ++step)
        {
            CHECK(world.Step());
            for (const BodyId id : man.limbs)
                fastest = std::max(fastest, Length(world.Read(id).speed));
            if (i > 0)
                wrong = std::max(
                    wrong, Length(Less(Inside(world.Read(man.limbs[1]).place, world.Read(arrow).place.at), held)));
        }
        CHECK(wrong < 1e-3f);
        CHECK(fastest < 600);
        for (const BodyId id : man.limbs)
        {
            CHECK(!world.Read(id).awake);
            ends[i].push_back(world.Read(id).place);
        }
    }
    for (size_t limb = 0; limb < ends[0].size(); ++limb)
        CHECK(Far(ends[0][limb], ends[1][limb]) == 0 && Far(ends[0][limb], ends[2][limb]) == 0);
}

TEST_CASE("an arrow goes along when what it sticks in is put elsewhere, grows or goes")
{
    World world;
    Body crate = Thing({Box({10, 10, 10})}, {0, 0, 0});
    crate.awake = false;
    const BodyId box = world.Add(crate);
    Body its = Arrow({0, -20, 0});
    its.motion = Motion::Driven;
    its.awake = false;
    const BodyId arrow = world.Add(its);
    CHECK(!world.Stick(box, arrow)); // The box is loose.
    CHECK(!world.Stick(arrow, arrow));
    CHECK(!world.Stick(arrow, BodyId()));
    CHECK(!world.Unstick(arrow));
    CHECK(world.Stick(arrow, box));
    its.place.at = {0, -40, 0};
    const BodyId second = world.Add(its);
    CHECK(!world.Stick(second, arrow)); // Not in what sticks itself.

    CHECK(world.Put(box, {{100, 0, 50}, About({0, 0, 1}, 90)}, Others::Sleep));
    CHECK(Length(Less(world.Read(arrow).place.at, {120, 0, 50})) < 1e-3f);
    CHECK(!world.Read(box).awake);
    CHECK(world.Ray({130, 0, 60}, {130, 0, 40}).who.body == arrow);
    CHECK(world.SetSize(box, 2));
    CHECK(Length(Less(world.Read(arrow).place.at, {140, 0, 50})) < 1e-3f);
    CHECK(world.SetSize(box, 1));
    // The game puts the arrow deeper.
    CHECK(world.Put(arrow, {{115, 0, 50}, About({0, 0, 1}, 90)}, Others::Sleep));
    CHECK(world.Put(box, {{0, 0, 0}, Turn()}, Others::Sleep));
    CHECK(Length(Less(world.Read(arrow).place.at, {0, -15, 0})) < 1e-3f);

    // Let go while the box flies and turns: with the speed that it had there.
    CHECK(world.SetSpeed(box, {50, 0, 0}, {0, 0, 2}));
    CHECK(world.SetMotion(arrow, Motion::Loose));
    CHECK(Near(world.Read(arrow).speed.x, 50 + 2 * 15, 1e-2));
    CHECK(Near(world.Read(arrow).spin.z, 2, 1e-4));
    CHECK(!world.Unstick(arrow));

    CHECK(world.Stick(second, box));
    Steps(world, 5);
    const Place last = world.Read(second).place;
    world.Remove(box);
    Steps(world, 5);
    CHECK(Far(world.Read(second).place, last) < 1e-5f);
    CHECK(!world.Unstick(second));
    world.Remove(second);
    CHECK(!world.Has(second));
}

TEST_CASE("a thing that hangs tilts when its middle goes elsewhere, and hangs straight again when it is put back")
{
    World world;
    Body bag = Thing({Box({9, 9, 24})}, {0, 0, -40}, 20);
    const float hard = 20 * (81 + 576) / 3.0f;
    bag.inertia[0] = bag.inertia[4] = hard;
    bag.inertia[8] = hard;
    const BodyId body = world.Add(bag);
    Joint hook;
    hook.kind = Joint::Kind::Ball;
    hook.one = body;
    hook.its.at = {0, 0, 40};
    CHECK(static_cast<bool>(world.AddJoint(hook)));
    const Medium thick{1, 3, 3, 3, {}};
    CHECK(world.Enter(body, thick)); // So that it is calm sooner.
    Steps(world, 60);
    CHECK(Near(Length(world.Middle(body)), 0, 1e-4));
    const Place before = world.Read(body).place;
    CHECK(world.SetMiddle(body, {0, -4, 0}));
    CHECK(Far(world.Read(body).place, before) < 1e-3f);
    CHECK(Near(world.Middle(body).y, -4, 1e-3));
    Steps(world, 600);
    Place place = world.Read(body).place;
    // The new middle hangs right under the hook.
    Vec middle = Plus(place.at, Rotated(place.turn, {0, -4, 0}));
    CHECK(std::hypot(middle.x, middle.y) < 0.1f);
    CHECK(Near(Length(middle), std::hypot(4.0f, 40.0f), 0.1));
    CHECK(Rotated(place.turn, {0, 1, 0}).z > 0.09f);
    CHECK(world.SetSize(body, 1.5f));
    CHECK(Near(world.Middle(body).y, -4, 1e-3));
    CHECK(world.SetSize(body, 1));
    CHECK(world.SetMiddle(body, {}));
    Steps(world, 600);
    place = world.Read(body).place;
    CHECK(std::hypot(place.at.x, place.at.y) < 0.1f);
    CHECK(!world.SetMiddle(body, {BAD, 0, 0}));
    CHECK(!world.SetMiddle(AddStill(world, Box({1, 1, 1}), {500, 0, 0}), {}));

    // What turns goes on turning about the same line.
    World empty(Settings{1.0f / 70, {}});
    Body free = Thing({Box({9, 9, 24})}, {}, 20);
    free.damping = free.spinDamping = 0;
    const BodyId top = empty.Add(free);
    CHECK(empty.SetSpeed(top, {}, {0, 0, 3}));
    CHECK(empty.SetMiddle(top, {5, 0, 0}));
    CHECK(Near(empty.Read(top).speed.y, 15, 1e-2));
    CHECK(Near(empty.Read(top).spin.z, 3, 1e-4));
}

TEST_CASE("an arrow that bounces off a floor hops, clatters and lies flat")
{
    std::vector<float> stills;
    float lowest = 1e9f, highest = 0, slanting = 0, up = 0;
    int asleep = 0, onEdge = 0;
    constexpr int SHOTS = 300;
    Random any(11);
    for (int i = 0; i < SHOTS; ++i)
    {
        World world;
        AddStill(world, Floor(600, 12));
        const float down = any(12, 80) * 3.14159265f / 180, about = any(0, 6.2831853f);
        const Vec way{std::cos(down) * std::cos(about), std::cos(down) * std::sin(about), -std::sin(down)};
        const Vec tip{any(-50, 50), any(-50, 50), 0.7f};
        // As the game lets go: a tenth of the speed, mirrored, and end over end.
        Body arrow = Arrow(Plus(tip, way, -TIP), Along(way, any(0, 360)));
        const float fast = any(44, 125);
        arrow.speed = {way.x * fast, way.y * fast, -way.z * fast};
        const Vec side = Cross(way, {0, 0, 1});
        const float turns = 7.5f / std::max(Length(side), 1e-3f);
        arrow.spin = {side.x * turns, side.y * turns, 0};
        const BodyId id = world.Add(arrow);
        float still = 0;
        Vec before = world.Read(id).place.at;
        for (int step = 0; step < 420 && world.Read(id).awake; ++step)
        {
            CHECK(world.Step());
            const State now = world.Read(id);
            lowest = std::min(lowest, now.place.at.z);
            highest = std::max(highest, now.place.at.z);
            if (Length(Less(now.place.at, before)) > 0.05f)
                still = static_cast<float>(step) * STEP;
            before = now.place.at;
        }
        const State end = world.Read(id);
        asleep += end.awake ? 0 : 1;
        stills.push_back(still);
        slanting = std::max(slanting, std::abs(Rotated(end.place.turn, {0, 1, 0}).z));
        up = std::max(up, end.place.at.z);
        onEdge += end.place.at.z < 1.4f ? 0 : 1;
    }
    std::sort(stills.begin(), stills.end());
    std::printf("bounced arrows: lowest %.2f, highest %.1f, still after %.2f s for half, %.2f for nine of ten, %.2f "
                "for the last, slanting %.3f, %.2f above the "
                "floor, %d asleep\n",
                lowest, highest, stills[SHOTS / 2], stills[SHOTS * 9 / 10], stills.back(), slanting, up, asleep);
    CHECK(lowest > 0.4f);
    CHECK(highest < 60);
    CHECK(stills[SHOTS * 9 / 10] < 2.5f); // Of all together, for one shot in hundreds rolls on for longer.
    CHECK(stills.back() < 6);
    CHECK_EQ(asleep, SHOTS);
    CHECK(slanting < 0.02f);
    // Now and then one stays on its narrow edge: 48 of 8,400 other shots. [own]
    CHECK(onEdge <= SHOTS / 100);
    CHECK(up < 2.6f);
}

TEST_CASE("an arrow never comes out behind the face that it hit")
{
    // A room of thin triangles, that nothing may leave, with a thin wall, a step and a corner in it.
    Piece room = Floor(100, 4);
    const auto wall = [&](Vec a, Vec b, Vec c, Vec d)
    {
        const std::uint32_t first = static_cast<std::uint32_t>(room.points.size());
        for (const Vec& p : {a, b, c, d})
            room.points.push_back(p);
        for (const std::uint32_t corner : {0u, 1u, 2u, 0u, 2u, 3u})
            room.corners.push_back(first + corner);
    };
    wall({-100, -100, 0}, {100, -100, 0}, {100, -100, 150}, {-100, -100, 150});
    wall({-100, 100, 0}, {100, 100, 0}, {100, 100, 150}, {-100, 100, 150});
    wall({-100, -100, 0}, {-100, 100, 0}, {-100, 100, 150}, {-100, -100, 150});
    wall({100, -100, 0}, {100, 100, 0}, {100, 100, 150}, {100, -100, 150});
    wall({-100, -100, 150}, {100, -100, 150}, {100, 100, 150}, {-100, 100, 150});
    Random any(23);
    const Shape ball = Ball();
    int out = 0, behind = 0, hits = 0;
    for (int round = 0; round < 40; ++round)
    {
        World world;
        room.rounding = round % 2 == 0 ? 0 : 0.7f;
        AddStill(world, room);
        AddStill(world, Box({40, 1, 30}), {0, 30, 30});
        std::vector<BodyId> arrows;
        for (int i = 0; i < 25; ++i)
        {
            // It flies from the middle of the room, at a full draw or a short one.
            const Vec way = any.Way(), from{any(-30, 30), any(-60, 0), any(40, 100)};
            const Only world0(0);
            const Found found = world.Sweep(ball, {from, Turn()}, Plus(from, way, 500), &world0);
            CHECK(static_cast<bool>(found));
            if (!found)
                continue;
            ++hits;
            const Vec tip = Plus(from, way, 500 * found.share);
            behind += Dot(Less(tip, found.point), found.away) > 0 ? 0 : 1;
            Body arrow = Arrow(Plus(tip, way, -TIP), Along(way, any(0, 360)));
            arrow.layer = 1;
            const float fast = any(44, 125), into = Dot(way, found.away);
            arrow.speed = Plus({way.x * fast, way.y * fast, way.z * fast}, found.away, -2 * into * fast);
            const Vec side = any.Way();
            arrow.spin = {side.x * 7.5f, side.y * 7.5f, side.z * 7.5f};
            // Shot so close by that its end would be in the wall behind: that is not what is asked here.
            if (world.Ray(tip, Plus(tip, way, -2 * TIP), &world0))
                continue;
            arrows.push_back(world.Add(arrow));
        }
        for (int step = 0; step < 300; ++step)
        {
            CHECK(world.Step());
            for (const State& state : world.Moved())
            {
                const Vec at = state.place.at;
                out += std::max(std::abs(at.x), std::abs(at.y)) > 100 || at.z < 0 || at.z > 150 ? 1 : 0;
            }
        }
    }
    std::printf("arrows in a room: %d shots\n", hits);
    CHECK_EQ(behind, 0);
    CHECK_EQ(out, 0);
}
