#include "Check.h"
#include "septim/draws/Draws.h"

#include <cmath>
#include <limits>
#include <map>
#include <random>
#include <utility>

using namespace septim::draws;

namespace
{
constexpr std::uint32_t INTO = 900, DEPTH = 901;

Pass World()
{
    Pass p;
    p.picture = INTO;
    p.depthPicture = DEPTH;
    p.window = {0, 0, 640, 480};
    return p;
}

Order Simple()
{
    Order o;
    o.vertexShader = 1;
    o.pixelShader = 2;
    o.mesh = {5, true, 30, 0, 0};
    return o;
}

// A way to give an order with its pictures.
struct Full
{
    Order order = Simple();
    std::vector<Picture> pictures;

    Full& With(std::uint8_t place, std::uint32_t picture, const Reading& reading = {}, std::uint32_t sizes = NONE)
    {
        pictures.push_back({place, picture, sizes, reading});
        order.reads = static_cast<std::uint16_t>(order.reads | 1U << (place & 15));
        return *this;
    }
    const Order& Get()
    {
        order.pictures = pictures.data();
        order.pictureCount = static_cast<std::uint32_t>(pictures.size());
        return order;
    }
};

std::uint32_t NumberOf(Draws& d, const Settings& s)
{
    Order o = Simple();
    o.settings = s;
    Told t;
    std::string error;
    return d.Add(o, t, error) ? t.settings : NONE;
}

std::string ErrorOf(Draws& d, const Order& o)
{
    Told t;
    std::string error;
    return d.Add(o, t, error) ? "" : error;
}
} // namespace

TEST_CASE("draws: only what differs is new, and at the start of a pass everything")
{
    Draws d;
    d.Begin(World());
    Told t;
    std::string error;
    Full a;
    a.With(0, 10).With(2, 12);
    REQUIRE(d.Add(a.Get(), t, error));
    CHECK(t.anew == (SHADERS | SETTINGS | MESH | CUT) && t.newPictures == 5);
    CHECK(t.pictures[0] == 10 && t.pictures[2] == 12 && t.readings[0] == 0 && t.readings[2] == 0);
    REQUIRE(d.Add(a.Get(), t, error));
    CHECK(t.anew == 0 && t.newPictures == 0);

    a.order.mesh.mesh = 6;
    a.pictures[1].picture = 13;
    REQUIRE(d.Add(a.Get(), t, error));
    CHECK(t.anew == MESH && t.newPictures == 4);
    a.pictures[0].reading.across = Reach::Edge;
    a.order.pixelShader = 3;
    REQUIRE(d.Add(a.Get(), t, error));
    CHECK(t.anew == SHADERS && t.newPictures == 1 && t.readings[0] == 1);
    a.order.settings.cutsOut = true;
    a.order.cutOff = 128;
    REQUIRE(d.Add(a.Get(), t, error));
    CHECK(t.anew == (SETTINGS | CUT_OFF) && t.settings == 1);
    a.order.cutOff = 100;
    REQUIRE(d.Add(a.Get(), t, error));
    CHECK(t.anew == CUT_OFF && t.settings == 1);
    a.order.cuts = true;
    a.order.cut = {1, 2, 3, 4};
    REQUIRE(d.Add(a.Get(), t, error));
    CHECK_EQ(int{t.anew}, int{CUT});
    a.order.cuts = false;
    REQUIRE(d.Add(a.Get(), t, error));
    CHECK_EQ(int{t.anew}, int{CUT});

    // The same pass goes on, until its window is another one or something is cleared.
    Pass p = World();
    CHECK(!d.Begin(p));
    p.depth = Before::Clear;
    CHECK(d.Begin(p));
    REQUIRE(d.Add(a.Get(), t, error));
    CHECK(t.anew == (SHADERS | SETTINGS | CUT_OFF | MESH | CUT) && t.newPictures == 5);
    p.depth = Before::Keep;
    CHECK(!d.Begin(p));
    p.window.left = 512;
    CHECK(d.Begin(p));
    d.Forget();
    REQUIRE(d.Add(a.Get(), t, error));
    CHECK(t.anew == (SHADERS | SETTINGS | CUT_OFF | MESH | CUT) && t.newPictures == 5);
}

TEST_CASE("draws: settings that do the same have one number")
{
    Draws d;
    d.Begin(World());
    const Settings plain;
    CHECK_EQ(NumberOf(d, plain), 0U);

    Settings s;
    s.colour = {Factor::NewAlpha, Factor::OneMinusNewAlpha, Join::Largest};
    s.alpha.forNew = Factor::Zero;
    s.alphaStays = Compare::Same;
    s.stencil.number = 7;
    s.stencil.passes = Mark::OneMore;
    CHECK_EQ(NumberOf(d, s), 0U);
    s.mixes = true;
    CHECK_EQ(NumberOf(d, s), 1U);
    s = plain;
    s.mixes = true; // New times 1, and nothing of what is there.
    CHECK_EQ(NumberOf(d, s), 0U);

    s = plain;
    s.testsDepth = false;
    CHECK_EQ(NumberOf(d, s), 2U);
    s.depth = Compare::Above;
    s.writesDepth = false;
    CHECK_EQ(NumberOf(d, s), 2U);
    CHECK(!d.AllSettings()[2].writesDepth);
    s.testsDepth = true;
    s.depth = Compare::Always;
    CHECK_EQ(NumberOf(d, s), 2U);
    s.writesDepth = true; // Writes everywhere.
    CHECK_EQ(NumberOf(d, s), 3U);

    // A mirrored thing without its back is any thing without its front.
    s = plain;
    s.mirrored = true;
    CHECK_EQ(NumberOf(d, s), 4U);
    s.mirrored = false;
    s.drawn = Sides::Back;
    CHECK_EQ(NumberOf(d, s), 4U);
    CHECK(d.AllSettings()[4].drawn == Sides::Back);
    s.drawn = Sides::Both;
    CHECK_EQ(NumberOf(d, s), 5U);
    s.mirrored = true;
    CHECK_EQ(NumberOf(d, s), 5U);

    s = plain;
    s.stencil.on = true;
    CHECK_EQ(NumberOf(d, s), 6U);
    s.stencil.reads = 1;
    CHECK_EQ(NumberOf(d, s), 7U);
    CHECK_EQ(NumberOf(d, plain), 0U);
    CHECK_EQ(d.AllSettings().size(), std::size_t{8});
}

TEST_CASE("draws: how a channel mixes that is not written does not count")
{
    Draws d;
    d.Begin(World());
    Settings s;
    s.mixes = true;
    s.colour = s.alpha = {Factor::NewAlpha, Factor::OneMinusNewAlpha, Join::Add};
    CHECK_EQ(NumberOf(d, s), 0U);
    s.channels = COLOUR;
    CHECK_EQ(NumberOf(d, s), 1U);
    s.alpha.forNew = Factor::Zero;
    CHECK_EQ(NumberOf(d, s), 1U);
    CHECK(d.AllSettings()[1].mixes && d.AllSettings()[1].colour.forNew == Factor::NewAlpha);
    s.channels = ALPHA;
    CHECK_EQ(NumberOf(d, s), 2U);
    s.colour.forNew = Factor::Zero;
    CHECK_EQ(NumberOf(d, s), 2U);
    s.channels = 0;
    CHECK_EQ(NumberOf(d, s), 3U);
    CHECK(!d.AllSettings()[3].mixes);
    s.mixes = false;
    CHECK_EQ(NumberOf(d, s), 3U);
}

TEST_CASE("draws: a surface that is drawn once more on top of itself, with its depth moved")
{
    Draws d;
    d.Begin(World());
    Settings s;
    CHECK_EQ(NumberOf(d, s), 0U);
    s.writesDepth = false;
    s.cutByPlane = true;
    CHECK_EQ(NumberOf(d, s), 1U);
    s.movesDepth = -0.00001f;
    CHECK_EQ(NumberOf(d, s), 2U);
    s.movesBySlope = -0.5f;
    CHECK_EQ(NumberOf(d, s), 3U);
    CHECK(d.AllSettings()[3].movesDepth == -0.00001f && d.AllSettings()[3].movesBySlope == -0.5f);
    std::swap(s.movesDepth, s.movesBySlope);
    CHECK_EQ(NumberOf(d, s), 4U);
    s.movesDepth = 0.5f;
    CHECK_EQ(NumberOf(d, s), 5U);
    // No move, whatever its sign.
    s.movesDepth = -0.0f;
    s.movesBySlope = 0;
    CHECK_EQ(NumberOf(d, s), 1U);
    // Without the test nothing is held to it.
    s.testsDepth = false;
    CHECK_EQ(NumberOf(d, s), 6U);
    s.movesDepth = 1;
    s.movesBySlope = 2;
    CHECK_EQ(NumberOf(d, s), 6U);

    // The surface, then the same mesh again: only the settings are told anew.
    Order o = Simple();
    Told t;
    std::string error;
    REQUIRE(d.Add(o, t, error));
    o.settings.writesDepth = false;
    o.settings.movesDepth = -0.00001f;
    REQUIRE(d.Add(o, t, error));
    CHECK_EQ(int{t.anew}, int{SETTINGS});

    const std::size_t before = d.AllSettings().size();
    o.settings.movesDepth = std::numeric_limits<float>::infinity();
    CHECK(ErrorOf(d, o).find("no number") != std::string::npos);
    o.settings.movesDepth = 0;
    o.settings.movesBySlope = std::numeric_limits<float>::quiet_NaN();
    CHECK(ErrorOf(d, o).find("no number") != std::string::npos);
    CHECK_EQ(d.AllSettings().size(), before);
}

TEST_CASE("draws: every single setting counts")
{
    Settings on;
    on.mixes = on.cutsOut = on.stencil.on = true;
    on.colour = on.alpha = {Factor::NewAlpha, Factor::One, Join::Add};
    std::vector<Settings> all{on};
    const auto with = [&](auto change)
    {
        all.push_back(on);
        change(all.back());
    };
    with([](Settings& s) { s.mixes = false; });
    with([](Settings& s) { s.colour.forNew = Factor::There; });
    with([](Settings& s) { s.colour.forThere = Factor::There; });
    with([](Settings& s) { s.colour.join = Join::Smallest; });
    with([](Settings& s) { s.alpha.forNew = Factor::There; });
    with([](Settings& s) { s.alpha.forThere = Factor::There; });
    with([](Settings& s) { s.alpha.join = Join::Smallest; });
    with([](Settings& s) { s.testsDepth = false; });
    with([](Settings& s) { s.depth = Compare::Same; });
    with([](Settings& s) { s.writesDepth = false; });
    with([](Settings& s) { s.movesDepth = 1; });
    with([](Settings& s) { s.movesBySlope = 1; });
    with([](Settings& s) { s.drawn = Sides::Back; });
    with([](Settings& s) { s.cutsOut = false; });
    with([](Settings& s) { s.alphaStays = Compare::Same; });
    with([](Settings& s) { s.channels = COLOUR; });
    with([](Settings& s) { s.channels = 0; });
    with([](Settings& s) { s.cutByPlane = true; });
    with([](Settings& s) { s.stencil.on = false; });
    with([](Settings& s) { s.stencil.compare = Compare::Same; });
    with([](Settings& s) { s.stencil.number = 1; });
    with([](Settings& s) { s.stencil.reads = 1; });
    with([](Settings& s) { s.stencil.writes = 1; });
    with([](Settings& s) { s.stencil.fails = Mark::Set; });
    with([](Settings& s) { s.stencil.passes = Mark::Set; });
    with([](Settings& s) { s.stencil.behind = Mark::Set; });
    Draws d;
    d.Begin(World());
    for (int round = 0; round < 2; ++round)
        for (std::uint32_t i = 0; i < all.size(); ++i)
            CHECK_EQ(NumberOf(d, all[i]), i);
}

TEST_CASE("draws: the ways of reading a picture")
{
    Draws d;
    d.Begin(World());
    const auto number = [&](const Reading& r, std::uint32_t sizes = NONE)
    {
        Told t;
        std::string error;
        Full f;
        f.With(3, 10, r, sizes);
        return d.Add(f.Get(), t, error) ? t.readings[3] : NONE;
    };
    Reading r;
    CHECK_EQ(number(r), 0U);
    r.shift = -0.25f;
    CHECK_EQ(number(r), 1U);
    // A picture of one size is read without smaller ones, whatever is asked, and then a shift does nothing.
    CHECK_EQ(number(r, 1), 2U);
    CHECK(d.AllReadings()[2].between == Filter::Off);
    r.between = Filter::Off;
    CHECK_EQ(number(r), 2U);
    r.shift = 0;
    CHECK_EQ(number(r), 2U);
    r.smaller = Filter::Nearest;
    CHECK_EQ(number(r), 3U);
    r = Reading();
    r.shift = -0.0f;
    CHECK_EQ(number(r), 0U);
    r.down = Reach::Edge;
    CHECK_EQ(number(r), 4U);
    r.down = Reach::Repeat;
    r.deep = Reach::Edge;
    CHECK_EQ(number(r), 5U);
}

TEST_CASE("draws: orders that cannot be right get a message, and leave nothing behind")
{
    Draws d;
    CHECK(ErrorOf(d, Simple()).find("before the first pass") != std::string::npos);
    d.Begin(World());
    CHECK_EQ(ErrorOf(d, Simple()), std::string());

    Full f;
    f.order.settings.cutByPlane = true; // New settings, that must not get a number.
    f.With(1, 10).With(4, 11);
    f.pictures.pop_back();
    CHECK(ErrorOf(d, f.Get()).find("no picture at place 4") != std::string::npos);
    f.With(4, NONE);
    CHECK(ErrorOf(d, f.Get()).find("no picture at place 4") != std::string::npos);
    f.pictures.back().picture = INTO;
    CHECK(ErrorOf(d, f.Get()).find("drawn into") != std::string::npos);
    f.pictures.back().picture = DEPTH;
    CHECK(ErrorOf(d, f.Get()).find("drawn into") != std::string::npos);
    f.pictures.back() = {1, 11, NONE, {}};
    CHECK(ErrorOf(d, f.Get()).find("two pictures at place 1") != std::string::npos);
    f.pictures.back() = {16, 11, NONE, {}};
    CHECK(ErrorOf(d, f.Get()).find("place 16") != std::string::npos);
    f.pictures.back() = {4, 11, NONE, {}};
    f.pictures.back().reading.larger = Filter::Off;
    CHECK(ErrorOf(d, f.Get()).find("does not exist") != std::string::npos);
    f.pictures.back().reading = {};
    f.pictures.back().reading.shift = std::numeric_limits<float>::quiet_NaN();
    CHECK(ErrorOf(d, f.Get()).find("does not exist") != std::string::npos);
    f.pictures.back().reading.shift = 0.5f;

    f.order.settings.cutsOut = true;
    f.order.cutOff = 300;
    CHECK(ErrorOf(d, f.Get()).find("cut-off of 300") != std::string::npos);
    f.order.cutOff = 255;
    f.order.settings.channels = 16;
    CHECK(ErrorOf(d, f.Get()).find("value that does not exist") != std::string::npos);
    f.order.settings.channels = ALL;
    f.order.settings.depth = static_cast<Compare>(8);
    CHECK(ErrorOf(d, f.Get()).find("value that does not exist") != std::string::npos);
    f.order.settings.depth = Compare::Same;
    f.order.vertexShader = NONE;
    CHECK(ErrorOf(d, f.Get()).find("vertex shader") != std::string::npos);
    Order o = Simple();
    o.pictureCount = 1;
    CHECK(!ErrorOf(d, o).empty());

    CHECK(d.AllSettings().size() == 1 && d.AllReadings().empty());
    Told t;
    std::string error;
    REQUIRE(d.Add(Simple(), t, error));
    CHECK_EQ(int{t.anew}, 0);
    f.order.vertexShader = 1;
    CHECK_EQ(ErrorOf(d, f.Get()), std::string());
}

TEST_CASE("draws: what is allowed although it looks odd")
{
    Draws d;
    d.Begin(World());
    // Writes nothing at all, and only counts pixels.
    Order o = Simple();
    o.settings.channels = 0;
    o.settings.writesDepth = false;
    o.counter = 3;
    CHECK_EQ(ErrorOf(d, o), std::string());
    // Reads the depth picture without writing it.
    Full f;
    f.With(0, DEPTH);
    f.order.settings.writesDepth = false;
    CHECK_EQ(ErrorOf(d, f.Get()), std::string());
    // A picture that the shader does not read does not count, not even a wrong one.
    f.pictures.push_back({5, INTO, NONE, {}});
    Told t;
    std::string error;
    REQUIRE(d.Add(f.Get(), t, error));
    CHECK_EQ(int{t.newPictures}, 0);
    // A cut-off without cut-out does not count.
    o.cutOff = 300;
    CHECK_EQ(ErrorOf(d, o), std::string());
}

TEST_CASE("draws: the window is moved half a pixel")
{
    const View v = ViewOf({512, 1024, 512, 256});
    CHECK(v.left == 512.5f && v.top == 1024.5f && v.wide == 512 && v.high == 256);
}

TEST_CASE("draws: a card that takes only what is new holds every order, in any row of draws")
{
    std::mt19937 random(3);
    const auto below = [&](std::uint32_t most) { return static_cast<std::uint32_t>(random() % most); };
    std::vector<Full> orders(60);
    for (Full& f : orders)
    {
        f.order.vertexShader = below(3);
        f.order.pixelShader = below(3);
        f.order.settings.cutsOut = below(2) == 0;
        f.order.settings.writesDepth = below(2) == 0;
        f.order.cutOff = below(4);
        f.order.mesh.mesh = below(5);
        f.order.cuts = below(3) == 0;
        f.order.cut.left = below(3);
        for (std::uint8_t place = 0; place < PLACES; ++place)
            if (below(5) == 0)
            {
                Reading r;
                r.shift = static_cast<float>(below(3));
                f.With(place, below(4), r);
            }
        f.Get();
    }
    Draws d;
    std::string error;
    std::map<const Full*, std::uint32_t> numbers;
    std::uint32_t vertex = NONE, pixel = NONE, settings = NONE, cutOff = NONE, mesh = NONE;
    bool cuts = false;
    Rectangle cut;
    std::uint32_t pictures[PLACES], readings[PLACES];
    int wrong = 0;
    for (int step = 0; step < 20000; ++step)
    {
        Pass p = World();
        p.window.left = step / 37 % 3 * 512U;
        if (d.Begin(p))
        {
            // Nothing is left of what the card had.
            vertex = pixel = settings = cutOff = mesh = NONE;
            cuts = !cuts;
            for (std::uint32_t i = 0; i < PLACES; ++i)
                pictures[i] = readings[i] = NONE;
        }
        const Full& f = orders[below(60)];
        const Order& o = f.order;
        Told t;
        if (!d.Add(o, t, error))
        {
            ++wrong;
            continue;
        }
        if ((t.anew & SHADERS) != 0)
        {
            vertex = o.vertexShader;
            pixel = o.pixelShader;
        }
        if ((t.anew & SETTINGS) != 0)
            settings = t.settings;
        if ((t.anew & CUT_OFF) != 0)
            cutOff = o.cutOff;
        if ((t.anew & MESH) != 0)
            mesh = o.mesh.mesh;
        if ((t.anew & CUT) != 0)
        {
            cuts = o.cuts;
            cut = o.cut;
        }
        for (std::uint32_t i = 0; i < PLACES; ++i)
            if ((t.newPictures >> i & 1) != 0)
            {
                pictures[i] = t.pictures[i];
                readings[i] = t.readings[i];
            }
        wrong += vertex != o.vertexShader || pixel != o.pixelShader || settings != t.settings || mesh != o.mesh.mesh;
        wrong += (o.settings.cutsOut && cutOff != o.cutOff) || cuts != o.cuts || (cuts && cut.left != o.cut.left);
        for (const Picture& picture : f.pictures)
            wrong += pictures[picture.place] != picture.picture ||
                     d.AllReadings()[readings[picture.place]].shift != picture.reading.shift;
        const auto first = numbers.emplace(&f, t.settings).first;
        wrong += first->second != t.settings;
    }
    CHECK_EQ(wrong, 0);
    CHECK(d.AllSettings().size() == 4 && d.AllReadings().size() == 3);
}
