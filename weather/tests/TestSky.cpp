#include "Made.h"

namespace
{
// Outside in a land, with a weather there already.
Sky Outside(const Almanac& almanac, Id climate, Id region = 0, double hour = 12)
{
    Sky sky;
    GoTo(sky, Where::Outside, climate, region, GAME);
    Update(sky, hour, almanac, Even(), GAME);
    return sky;
}
// From clear to rain, just begun.
Sky ToRain(const Almanac& almanac, double hour = 12)
{
    Sky sky = Outside(almanac, LAND_CLIMATE, 0, hour);
    SetWeather(sky, RAINY, false);
    Update(sky, hour, almanac, Even(), GAME);
    return sky;
}
} // namespace

TEST_CASE("sky: where a climate comes from")
{
    CHECK_EQ(ClimateHere(Where::Outside, 0, 5, GAME), 0x15Fu);
    CHECK_EQ(ClimateHere(Where::Outside, 7, 5, GAME), 7u);
    CHECK_EQ(ClimateHere(Where::RoomLikeOutside, 0, 5, GAME), 0x15Fu);
    CHECK_EQ(ClimateHere(Where::RoomLikeOutside, 7, 5, GAME), 7u);
    CHECK_EQ(ClimateHere(Where::Room, 7, 5, GAME), 5u);
    CHECK_EQ(ClimateHere(Where::Room, 7, 0, GAME), 0x15Fu);
}

TEST_CASE("sky: which region counts")
{
    Almanac all = Make();
    const auto at = [&](float x, float y, Id world = WORLD) { return RegionAt(all, {TOWN, COAST}, world, x, y); };
    CHECK(at(10, 50) == TOWN && at(150, 50) == COAST && at(300, 50) == 0 && at(10, 50, 0x999) == 0);
    CHECK_EQ(at(75, 50), TOWN); // The first one found.
    CHECK_EQ(RegionAt(all, {COAST, TOWN}, WORLD, 75, 50), COAST);
    CHECK_EQ(RegionAt(all, {COAST}, WORLD, 10, 50), 0u); // The land does not name it.
    all.regions[1].priority = 60;
    CHECK_EQ(at(75, 50), COAST);
    all.regions[0].goesBeforeOthers = true;
    CHECK_EQ(at(75, 50), TOWN);
    all.regions[0].weathers.clear(); // One with a list wins.
    CHECK_EQ(at(75, 50), COAST);
    all.regions[1].outlines.push_back({{-50, 0}, {-10, 0}, {-10, 100}});
    CHECK(at(-20, 50) == COAST && at(-45, 90) == 0);
}

TEST_CASE("sky: how long until a new one, and how long a change takes")
{
    CHECK_LIKE(HoursToWait(0, GAME), 23);
    CHECK_NEAR(HoursToWait(139, GAME), 11.0, 0.05);
    CHECK_NEAR(HoursToWait(174, GAME), 7.99, 0.005);
    CHECK_LIKE(HoursToWait(255, GAME), 1);
    CHECK_LIKE(HoursOfChange(255, GAME), 0.99);
    CHECK_LIKE(HoursOfChange(230, GAME), 0.894);
    CHECK_LIKE(HoursOfChange(173, GAME), 0.675);
    CHECK_LIKE(HoursOfChange(66, GAME), 0.264);
    CHECK_LIKE(HoursOfChange(25, GAME), 0.106);
    CHECK_LIKE(HoursOfChange(14, GAME), 0.064);
    CHECK_LIKE(HoursOfChange(0, GAME), 0.01);
}

TEST_CASE("sky: a draw goes from the largest chance to the smallest")
{
    const std::vector<Chance> list = {{1, 10}, {2, 60}, {3, 0}, {4, 30}, {5, -7}};
    CHECK(Draw(list, 0) == 2 && Draw(list, 59) == 2 && Draw(list, 60) == 4 && Draw(list, 89) == 4);
    CHECK(Draw(list, 90) == 1 && Draw(list, 99) == 1 && Draw(list, 100) == 2);
    CHECK(Draw({}, 5) == 0 && Draw({{1, 0}, {2, -1}}, 5) == 0);
    // Of two that are equal, the first one in the list.
    CHECK(Draw({{1, 10}, {2, 10}}, 9) == 1 && Draw({{1, 10}, {2, 10}}, 10) == 2);
    // The sum need not be 100.
    CHECK(Draw({{1, 30}, {2, 40}}, 39) == 2 && Draw({{1, 30}, {2, 40}}, 40) == 1 && Draw({{1, 30}, {2, 40}}, 70) == 2);
}

TEST_CASE("sky: who wins")
{
    const Almanac all = Make();
    Sky sky = Outside(all, LAND_CLIMATE, TOWN);
    CHECK(sky.now == CLOUDS && !sky.Changing() && sky.share == 1 && sky.usual == CLEAR);
    CHECK_EQ(sky.regions.size(), 2u);
    // In an ordinary room the weather goes on; one that is like outside has no region.
    GoTo(sky, Where::Room, 0, 0, GAME);
    Update(sky, 12.1, all, Even(), GAME);
    CHECK(sky.now == CLOUDS && sky.region == TOWN);
    GoTo(sky, Where::RoomLikeOutside, LAND_CLIMATE, 0, GAME);
    Update(sky, 12.2, all, Even(), GAME);
    CHECK(sky.now == CLEAR && sky.before == CLOUDS);
    // A script wins, also of the region.
    sky = Outside(all, LAND_CLIMATE, TOWN);
    SetWeather(sky, SNOWY, true);
    Update(sky, 12, all, Even(), GAME);
    CHECK_EQ(sky.now, SNOWY);
    Release(sky);
    CHECK_EQ(sky.forced, 0u);
    Update(sky, 13.5, all, Even(), GAME);
    CHECK(sky.now == CLOUDS && sky.before == SNOWY && sky.share == 0); // With an ordinary change.
    // Another climate: everything begins again, at once.
    SetWeather(sky, SNOWY, true);
    GoTo(sky, Where::Outside, WILD_CLIMATE, 0, GAME);
    Update(
        sky, 13.6, all, [] { return 0u; }, GAME);
    CHECK(sky.now == RAINY && !sky.Changing() && sky.forced == 0);
    // No list, or weathers that nobody knows: the usual one.
    GoTo(sky, Where::Outside, 0x999, 0, GAME);
    Update(sky, 13.6, all, Even(), GAME);
    CHECK_EQ(sky.now, 0x15Eu);
}

TEST_CASE("sky: a change goes evenly, and a new wish waits")
{
    const Almanac all = Make();
    Sky sky = ToRain(all);
    CHECK(sky.now == RAINY && sky.before == CLEAR && sky.share == 0 && sky.lastChange == 12);
    Update(sky, 12.495, all, Even(), GAME);
    CHECK_LIKE(sky.share, 0.5);
    ForceWeather(sky, sky.now, false);
    sky = ToRain(all, 23.5); // Over midnight.
    Update(sky, 0.24, all, Even(), GAME);
    CHECK_LIKE(sky.share, 0.74 / 0.99);
    SetWeather(sky, SNOWY, false);
    CHECK_EQ(sky.now, RAINY);
    Update(sky, 0.5, all, Even(), GAME); // Done, and the next begins.
    CHECK(sky.now == SNOWY && sky.before == RAINY && sky.share == 0 && !sky.hurried);
}

TEST_CASE("sky: what is left of a running change is hurried")
{
    const Almanac all = Make();
    Sky sky = ToRain(all);
    CHECK(!sky.hurried); // Nothing ran when the script asked.
    Update(sky, 12 + 0.4 * 0.99, all, Even(), GAME);
    SetWeather(sky, SNOWY, false);
    CHECK(sky.hurried);
    CHECK_LIKE(sky.hurriedAt, 0.4);
    Update(sky, 12 + 0.45 * 0.99, all, Even(), GAME);
    CHECK_LIKE(sky.share, 0.65);
    SetWeather(sky, CLOUDS, false); // Not twice as fast.
    Update(sky, 12 + 0.50 * 0.99, all, Even(), GAME);
    CHECK_LIKE(sky.share, 0.9);
    Update(sky, 12 + 0.53 * 0.99, all, Even(), GAME);
    CHECK(sky.now == CLOUDS && sky.before == RAINY && !sky.hurried && sky.hurriedAt == 0);
}

TEST_CASE("sky: what scripts order")
{
    const Almanac all = Make();
    Sky sky = Outside(all, LAND_CLIMATE, TOWN);
    SetWeather(sky, SNOWY, false);
    CHECK(sky.usual == SNOWY && sky.region == 0 && sky.forced == 0);
    Update(sky, 12, all, Even(), GAME);
    CHECK_EQ(sky.now, SNOWY);
    Update(sky, 13.5, all, Even(), GAME);
    GoTo(sky, Where::Outside, LAND_CLIMATE, TOWN, GAME); // Another land gives the region back.
    Update(sky, 13.5, all, Even(), GAME);
    CHECK_EQ(sky.now, CLOUDS);

    sky = ToRain(all);
    sky.region = TOWN;
    ForceWeather(sky, SNOWY, false);
    CHECK(sky.now == SNOWY && !sky.Changing() && sky.share == 1 && sky.region == 0 && sky.forced == 0);
    Update(sky, 12.1, all, Even(), GAME);
    CHECK(sky.now == SNOWY && !sky.Changing());
    // With the 1 the usual one is emptied. What is drawn at the next picture comes later, with an ordinary change.
    ForceWeather(sky, STORM, true);
    CHECK(sky.now == STORM && sky.forced == STORM && sky.usual == 0);
    Update(sky, 12.2, all, Even(), GAME);
    CHECK(sky.now == STORM && !sky.Changing() && sky.usual == CLEAR && sky.regions.size() == 2);
    Release(sky);
    Update(sky, 12.3, all, Even(), GAME);
    CHECK(sky.now == CLEAR && sky.before == STORM && sky.share == 0 && sky.lastChange == 12.3);
    // Without the 1 what was forced is let go.
    ForceWeather(sky, STORM, true);
    ForceWeather(sky, SNOWY, false);
    CHECK(sky.now == SNOWY && sky.forced == 0 && sky.usual == SNOWY);
    // One draw, also in a climate without a list.
    int draws = 0;
    const Dice counted = [&] { return static_cast<std::uint32_t>(++draws); };
    GoTo(sky, Where::Outside, 0x999, 0, GAME);
    ForceWeather(sky, STORM, true);
    Update(sky, 12.3, all, counted, GAME);
    Update(sky, 12.4, all, counted, GAME);
    CHECK(draws == 2 && sky.usual == GAME.usualWeather); // One for each of the two regions.
    // Before there is any weather, SetWeather does the same.
    Sky none;
    SetWeather(none, SNOWY, true);
    CHECK(none.now == SNOWY && none.forced == SNOWY && none.share == 1);
    SetWeather(none, 0, true);
    ForceWeather(none, 0, true);
    CHECK_EQ(none.now, SNOWY);
}

TEST_CASE("sky: a new one is drawn after its hours, and never the same")
{
    Almanac all = Make();
    all.climates[1].changeable = 0;
    Sky sky = Outside(all, WILD_CLIMATE);
    const Id first = sky.now;
    const Dice dice = Even(7);
    Update(sky, 10.9, all, dice, GAME); // 22.9 hours.
    CHECK(sky.now == first && !sky.Changing());
    for (int i = 0; i < 100 && !sky.Changing(); ++i)
        Update(sky, 11.0, all, dice, GAME);
    CHECK(sky.now != first && sky.lastChange == 11);

    // Fault that stays: who waits exactly 24 hours jumps over it.
    sky = Outside(all, WILD_CLIMATE);
    const Id same = sky.now;
    for (int day = 0; day < 50; ++day)
        Update(sky, 12, all, dice, GAME);
    CHECK(sky.now == same && !sky.Changing());
}

TEST_CASE("sky: the shares of time that the page works out")
{
    Almanac all = Make();
    const int chances[] = {35, 30, 15, 10, 5, 5};
    const double shares[] = {0.303, 0.280, 0.170, 0.120, 0.063, 0.063};
    all.regions[0].weathers.clear();
    for (int i = 0; i < 6; ++i)
    {
        const Id id = 0xA00 + static_cast<Id>(i);
        all.weathers.push_back(MakeWeather(id, PLEASANT));
        all.regions[0].weathers.push_back({id, chances[i]});
    }
    all.climates[0].changeable = 255; // The shares are the same, and it goes quicker.
    Sky sky = Outside(all, LAND_CLIMATE, TOWN);
    const Dice dice = Even(3);
    int counts[6] = {};
    constexpr int STEPS = 400000;
    for (int i = 1; i <= STEPS; ++i)
    {
        Update(sky, std::fmod(12 + i * 0.05, 24), all, dice, GAME);
        ++counts[sky.now - 0xA00];
    }
    for (int i = 0; i < 6; ++i)
        CHECK_NEAR(static_cast<double>(counts[i]) / STEPS, shares[i], 0.012);
}

TEST_CASE("sky: a journey")
{
    const Almanac all = Make();
    Sky sky = Outside(all, LAND_CLIMATE);
    SetWeather(sky, SNOWY, true);
    Update(sky, 12, all, Even(), GAME);
    GoTo(sky, Where::Outside, LAND_CLIMATE, COAST, GAME);
    Update(sky, 12.1, all, Even(), GAME, true);
    CHECK(sky.now == RAINY && !sky.Changing() && sky.forced == 0 && sky.share == 1);
}

TEST_CASE("sky: what a save keeps")
{
    const Almanac all = Make();
    Sky sky = Outside(all, LAND_CLIMATE, TOWN);
    SetWeather(sky, SNOWY, true);
    Update(sky, 12.25, all, Even(), GAME);
    Update(sky, 12.5, all, Even(), GAME);
    SetWeather(sky, RAINY, true);
    const SavedSky saved = Save(sky);
    CHECK(saved.now == SNOWY && saved.before == CLOUDS && saved.usual == CLEAR && saved.forced == RAINY);
    CHECK(saved.hour == 12.5f && saved.lastChange == 12.25f && saved.where == Where::Outside && saved.hurried);
    CHECK(saved.region == TOWN && saved.weatherOfRegion == CLOUDS);
    CHECK_LIKE(saved.share, 0.25 / 0.99);
    CHECK_LIKE(saved.hurriedAt, 0.25 / 0.99);
    Sky loaded = Load(saved, LAND_CLIMATE);
    CHECK(loaded.share == saved.share && loaded.hurried && loaded.hurriedAt == saved.hurriedAt);
    CHECK(loaded.regions.size() == 1 && loaded.regions[0].region == TOWN && loaded.regions[0].weather == CLOUDS);
    SavedSky odd;
    odd.share = 0.5f; // Without a change under way.
    odd.hurried = true;
    odd.hurriedAt = 0.5f;
    odd.region = TOWN;
    CHECK(Load(odd, 0).share == 1 && !Load(odd, 0).hurried && Load(odd, 0).hurriedAt == 0);
    CHECK(Load(odd, 0).regions.empty());
    odd.before = CLEAR;
    odd.share = odd.hurriedAt = 7;
    odd.region = 0;
    odd.weatherOfRegion = CLOUDS;
    CHECK(Load(odd, 0).share == 1 && Load(odd, 0).hurriedAt == 1 && Load(odd, 0).regions.empty());
    GoTo(loaded, Where::Outside, LAND_CLIMATE, TOWN, GAME);
    for (const double hour : {12.55, 12.6})
    {
        Update(sky, hour, all, Even(), GAME);
        Update(loaded, hour, all, Even(), GAME);
        CHECK(loaded.now == sky.now && loaded.before == sky.before);
        CHECK_LIKE(loaded.share, sky.share);
    }
    // Fault that stays: the other regions have none until the next draw, so the climate's weather is there.
    loaded = Load(Save(Outside(all, LAND_CLIMATE, TOWN)), LAND_CLIMATE);
    GoTo(loaded, Where::Outside, LAND_CLIMATE, COAST, GAME);
    Update(loaded, 12.1, all, Even(), GAME);
    CHECK_EQ(loaded.now, CLEAR);
}
