#include "Made.h"

namespace
{
Sky Between(Id before, Id now, float share)
{
    Sky sky;
    sky.before = before;
    sky.now = now;
    sky.share = share;
    sky.where = Where::Outside;
    return sky;
}
const Dice ALWAYS = [] { return 0u; };
const Dice NEVER = [] { return 1u; };
} // namespace

TEST_CASE("falling: rain at the end of a change")
{
    // From clear to rain, by the page.
    const double table[][2] = {{0, 0}, {0.25, 0}, {0.5, 0}, {0.79, 0}, {0.8, 0.02}, {0.9, 0.51}, {1, 1}};
    for (const auto& row : table)
        CHECK_NEAR(StrengthOfNew(static_cast<float>(row[0]), 203), row[1], 0.005);
    CHECK_NEAR(StrengthOfOld(0, 52), 1, 0.0001);
    CHECK_LIKE(StrengthOfOld(0.10235f, 52), 0.5);
    CHECK_EQ(StrengthOfOld(0.205f, 52), 0.0f);
    CHECK_EQ(StrengthOfOld(1, 52), 0.0f);
    // The bytes at both ends.
    CHECK(StrengthOfNew(0, 0) == 0 && StrengthOfNew(1, 255) == 1 && StrengthOfNew(0.998f, 255) == 0);
    CHECK(StrengthOfOld(0, 0) == 1 && StrengthOfOld(0.002f, 0) == 0);
    CHECK_LIKE(StrengthOfOld(0.5f, 255), 0.5);

    CHECK(DropsOf(0.5f, 1001) == 500 && DropsOf(0.0199f, 100) == 1 && DropsOf(2, 100) == 100 &&
          DropsOf(1, 0xFFFFFFFF) == 0xFFFFFFFF);
}

TEST_CASE("falling: what falls, and the answers")
{
    const Almanac all = Make();
    std::array<Fall, 2> falls = FallsNow(Between(CLEAR, RAINY, 0.9f), all);
    CHECK(falls[0].weather == 0 && falls[0].strength == 0 && falls[1].weather == RAINY && !falls[1].snow);
    CHECK_NEAR(falls[1].strength, 0.51, 0.005);
    // From rain to storm it is dry in between.
    falls = FallsNow(Between(RAINY, STORM, 0.5f), all);
    CHECK(falls[0].strength == 0 && falls[1].strength == 0);
    falls = FallsNow(Between(SNOWY, RAINY, 0.05f), all);
    CHECK(falls[0].snow && falls[0].strength > 0.7f && falls[1].strength == 0);
    CHECK_EQ(FallsNow(Between(0, RAINY, 1), all)[1].strength, 1.0f);

    Answers answers = Ask(Between(CLEAR, RAINY, 0.75f), all);
    CHECK(!answers.raining && !answers.snowing && answers.weather == RAINY && answers.share == 0.75f);
    CHECK_LIKE(answers.pleasant, 0.25);
    CHECK_LIKE(answers.wind, 0.8);
    CHECK(answers.cloudy == 0);
    answers = Ask(Between(SNOWY, CLOUDS, 0.1f), all);
    CHECK(answers.snowing && !answers.raining);
    CHECK_LIKE(answers.cloudy, 0.1);
    CHECK(Ask(Between(0, RAINY, 1), all).raining);
    // Only the four lowest bits count.
    Almanac odd = all;
    odd.weathers[0].kind = 193;
    CHECK(Ask(Between(0, CLEAR, 1), odd).pleasant == 1 && Ask(Between(0, CLEAR, 1), odd).cloudy == 0);

    Sky sky = Between(0, RAINY, 1);
    CHECK(SeesFalls(sky, false) && !SeesFalls(sky, true));
    sky.where = Where::Room;
    CHECK(!SeesFalls(sky, false) && Ask(sky, all).wind == 0);
}

TEST_CASE("falling: how often it thunders does not hang on the pictures")
{
    const Almanac all = Make();
    const Sky storm = Between(0, STORM, 1);
    // Two sounds, each 1 in 376 every 0.03 seconds: one in 5.64 seconds.
    for (const int pictures : {200, 60, 20, 5})
    {
        Thunder thunder;
        const Dice dice = Even(5);
        std::size_t strokes = 0;
        constexpr int SECONDS = 40000;
        for (int i = 0; i < SECONDS * pictures; ++i)
            strokes += Go(thunder, storm, all, 1.0 / pictures, {}, dice, GAME).size();
        CHECK_NEAR(SECONDS / static_cast<double>(strokes), 5.64, 0.2);
    }
}

TEST_CASE("falling: a stroke and its flash")
{
    Almanac all = Make();
    all.weathers[3].lightning = {255, 204, 102};
    Thunder thunder;
    CHECK(Go(thunder, Between(0, STORM, 1), all, 0.02, {}, ALWAYS, GAME).empty()); // No try yet.
    std::vector<Stroke> strokes = Go(thunder, Between(0, STORM, 1), all, 0.02, {}, ALWAYS, GAME);
    REQUIRE(strokes.size() == 2);
    CHECK(strokes[0].sound == THUNDER_A && strokes[0].weather == STORM && strokes[0].strength == 1);
    CHECK_EQ(thunder.flash, 1.0f);
    // What sounds does not begin again.
    strokes = Go(thunder, Between(0, STORM, 1), all, 0.03, {THUNDER_A}, ALWAYS, GAME);
    REQUIRE(strokes.size() == 1);
    CHECK_EQ(strokes[0].sound, THUNDER_B);

    Look look;
    for (std::size_t c = 0; c < 3; ++c)
        look.colours[SUNLIGHT][c] = look.colours[AMBIENT][c] = look.colours[LOWER_CLOUDS][c] = 0.5f;
    thunder.flash = 0.25f;
    LightUp(look, thunder, GAME);
    CHECK_LIKE(look.colours[SUNLIGHT][0], 0.75);
    CHECK_LIKE(look.colours[AMBIENT][0], 0.5125);
    CHECK_LIKE(look.colours[LOWER_CLOUDS][1], 0.7);
    CHECK_LIKE(look.colours[SUNLIGHT][2], 0.5); // Brighter than the lightning already.
    CHECK_LIKE(look.colours[HIGH][0], 0);
    thunder.flash = 1;
    LightUp(look, thunder, GAME);
    CHECK_LIKE(look.colours[SUNLIGHT][1], 0.8); // Never above it.

    Settings dark;
    dark.flashLasts = 0;
    Thunder unseen;
    CHECK_EQ(Go(unseen, Between(0, STORM, 1), all, 0.04, {}, ALWAYS, dark).size(), 2u);
    CHECK_EQ(unseen.flash, 0.0f);

    // Evenly to 0 in 0.3 seconds.
    Go(thunder, Between(0, STORM, 1), all, 0.15, {}, NEVER, GAME);
    CHECK_LIKE(thunder.flash, 0.5);
    Go(thunder, Between(0, STORM, 1), all, 0.15, {}, NEVER, GAME);
    CHECK_NEAR(thunder.flash, 0, 1e-6);
    Go(thunder, Between(0, STORM, 1), all, 0.15, {}, NEVER, GAME);
    CHECK_EQ(thunder.flash, 0.0f);
}

TEST_CASE("falling: thunder in a change, in rooms and with a rarity of 0")
{
    Almanac all = Make();
    // Repaired: in a change there is a flash as well, as strong as the thunder is then.
    Thunder thunder;
    std::vector<Stroke> strokes = Go(thunder, Between(CLEAR, STORM, 0.9f), all, 0.04, {}, ALWAYS, GAME);
    REQUIRE(!strokes.empty());
    CHECK_LIKE(strokes[0].strength, (0.9 - 205 / 255.0 * 0.999) / (1 - 205 / 255.0 * 0.999));
    CHECK_EQ(thunder.flash, strokes[0].strength);
    CHECK(Go(thunder, Between(CLEAR, STORM, 0.8f), all, 0.04, {}, ALWAYS, GAME).empty());
    CHECK_EQ(Go(thunder, Between(STORM, CLEAR, 0.1f), all, 0.04, {}, ALWAYS, GAME).size(), 2u);
    Sky room = Between(0, STORM, 1);
    room.where = Where::Room;
    CHECK(Go(thunder, room, all, 1, {}, ALWAYS, GAME).empty());
    // The same sounds in both weathers.
    all.weathers.push_back(all.weathers[3]);
    all.weathers.back().id = 0x9FF;
    all.weathers.back().thunderBegins = 0;
    CHECK_EQ(Go(thunder, Between(STORM, 0x9FF, 0.1f), all, 1, {}, ALWAYS, GAME).size(), 2u);
    all.weathers[3].thunderRare = 0;
    CHECK(Go(thunder, Between(0, STORM, 1), all, 1, {}, ALWAYS, GAME).empty());
}

TEST_CASE("falling: sounds")
{
    const Almanac all = Make();
    std::vector<Loud> sounds = SoundsNow(Between(CLEAR, RAINY, 0.9f), all, false);
    REQUIRE(sounds.size() == 2);
    CHECK(sounds[0].sound == WIND_SOUND && sounds[1].sound == RAIN_SOUND); // The wind is there once.
    CHECK_LIKE(sounds[0].loudness, 0.9);
    CHECK_NEAR(sounds[1].loudness, 0.51, 0.005);
    sounds = SoundsNow(Between(CLEAR, RAINY, 0.3f), all, false);
    REQUIRE(sounds.size() == 1);
    CHECK_LIKE(sounds[0].loudness, 0.7);
    CHECK(SoundsNow(Between(0, STORM, 1), all, false).empty()); // Thunder has a way of its own.
    CHECK(SoundsNow(Between(0, RAINY, 1), all, true).empty());
    Sky room = Between(0, RAINY, 1);
    room.where = Where::Room;
    CHECK(SoundsNow(room, all, false).empty());
}

TEST_CASE("falling: what the sun does to a vampire")
{
    const Climate usual;
    const auto harm = [&](double hour) { return SunHarm(1, hour, usual, 1, Where::Outside, false, GAME); };
    const double table[][2] = {{6, 0}, {7, 1.04}, {9, 1.88}, {12, 2}, {15, 1.96}, {18, 1.37}, {19.9, 0.10}};
    for (const auto& row : table)
        CHECK_NEAR(harm(row[0]), row[1], 0.0051);
    CHECK(harm(5.9) == 0 && harm(20.1) == 0 && harm(0) == 0);
    CHECK_LIKE(SunHarm(1, 12, usual, 84 / 255.0f, Where::Outside, false, GAME), 0.659);
    CHECK_LIKE(SunHarm(1, 12, usual, 25 / 255.0f, Where::RoomLikeOutside, false, GAME), 0.196);
    CHECK_LIKE(SunHarm(3, 12, usual, 1, Where::Outside, true, GAME), 1.2);
    CHECK_EQ(SunHarm(1, 12, usual, 1, Where::Room, false, GAME), 0.0f);
    CHECK_LIKE(SunHarm(1, 12, usual, 5, Where::Outside, false, GAME), 2); // No more than all of it.
}
