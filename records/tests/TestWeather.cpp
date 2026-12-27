// What the records of weathers, climates and regions say.
#include "Mods.h"
#include "septim/records/Weather.h"

#include <cmath>

using namespace mods;

namespace
{
template <class T> T Get(const Player& player, Id id)
{
    T form;
    std::string error;
    CHECK(Read(*player, id, form, error));
    CHECK_EQ(error, "");
    return form;
}
Bytes Made(const std::string& kind, const std::vector<Bytes>& fields)
{
    return Join({HeadOf(0), Top(kind, {Record(kind, 0x900, Join(fields))})});
}
std::string Skipped(const std::vector<Counted>& all)
{
    std::string text;
    for (const Counted& one : all)
        text += Text(one.kind) + " " + std::to_string(one.count) + ";";
    return text;
}
Bytes Counting(std::size_t count)
{
    Bytes bytes(count);
    for (std::size_t i = 0; i < count; ++i)
        bytes[i] = static_cast<std::uint8_t>(i + 1);
    return bytes;
}
} // namespace

TEST_CASE("weather: all fields of a weather")
{
    Bytes eye;
    for (int i = 1; i <= 14; ++i)
        Put(eye, static_cast<float>(i));
    const Player player(
        {{G, 0,
          Made("WTHR", {Field("EDID", std::string("Hail")), Field("CNAM", std::string("low.dds")),
                        Field("DNAM", std::string("high.dds")), Field("MODL", std::string("hail.nif")),
                        Field("MODB", Numbers(1.0f)), Field("NAM0", Counting(160)),
                        Field("FNAM", Numbers(1.0f, 2.0f, 3.0f, 4.0f)), Field("HNAM", eye), Field("DATA", Counting(15)),
                        Field("SNAM", Numbers(0x950u, 3u)), Field("SNAM", Numbers(0x951u, 1u))})}});
    const Weather one = Get<Weather>(player, 0x900);
    CHECK(one.id == 0x900 && one.editorName == "Hail" && one.falls == "hail.nif");
    CHECK(one.lowerClouds == "low.dds" && one.upperClouds == "high.dds");
    CHECK(one.colours[0][0] == (Colour{1, 2, 3}) && one.colours[0][3] == (Colour{13, 14, 15}));
    CHECK(one.colours[1][0] == (Colour{17, 18, 19}) && one.colours[9][3] == (Colour{157, 158, 159}));
    CHECK(one.fogNearByDay == 1 && one.fogFarByDay == 2 && one.fogNearByNight == 3 && one.fogFarByNight == 4);
    CHECK(one.eye[0] == 1 && one.eye[8] == 9 && one.eye[13] == 14);
    CHECK(one.wind == 1 && one.lowerCloudSpeed == 2 && one.upperCloudSpeed == 3 && one.change == 4);
    CHECK(one.glare == 5 && one.sunHarm == 6 && one.rainBegins == 7 && one.rainEnds == 8);
    CHECK(one.thunderBegins == 9 && one.thunderEnds == 10 && one.thunderRare == 11 && one.kind == 12);
    CHECK(one.lightning == (Colour{13, 14, 15}));
    REQUIRE(one.sounds.size() == 2);
    CHECK(one.sounds[0].sound == 0x950 && one.sounds[0].sort == 3 && one.sounds[1].sort == 1);
    CHECK_EQ(Skipped(one.skippedFields), "MODB 1;");
}

TEST_CASE("weather: an older or a short one")
{
    const auto with = [](const std::vector<Bytes>& fields) {
        return Get<Weather>(Player({{G, 0, Made("WTHR", fields)}}), 0x900);
    };
    // 12 bytes, and also 13 or 14: the lightning is white.
    for (const std::size_t size : {std::size_t{12}, std::size_t{14}})
    {
        const Weather old = with({Field("DATA", Counting(size))});
        CHECK(old.kind == 12 && old.lightning == (Colour{255, 255, 255}));
    }
    CHECK(with({Field("DATA", Counting(3))}).upperCloudSpeed == 3);
    // Without its end the ninth number for the eye is 1.1.
    const Weather eye = with({Field("HNAM", Numbers(5.0f, 6.0f))});
    CHECK(eye.eye[1] == 6 && eye.eye[2] == 0 && eye.eye[8] == 1.1f);
    const Weather bare = with({});
    CHECK(bare.sounds.empty() && bare.eye[8] == 1.1f && bare.kind == 0);
    CHECK(with({Field("NAM0", Counting(6))}).colours[0][0] == (Colour{1, 2, 3}));
    const Weather broken = with({Field("FNAM", Numbers(0x7FC00000u, 7.0f)), Field("SNAM", Bytes(4))});
    CHECK(broken.fogNearByDay == 0 && broken.fogFarByDay == 7);
    CHECK_EQ(Skipped(broken.skippedFields), "SNAM 1;");
}

TEST_CASE("weather: a climate, and one of a plug-in over it")
{
    const Bytes list = Numbers(0x901u, 60u, 0x902u, 30u, 0x903u, 0xFFFFFFFFu);
    const Bytes good =
        Made("CLMT", {Field("EDID", std::string("Here")), Field("WLST", list), Field("FNAM", std::string("sun.dds")),
                      Field("GNAM", std::string("glare.dds")), Field("MODL", std::string("stars.nif")),
                      Field("MODB", Numbers(1.0f)), Field("TNAM", Bytes{36, 60, 96, 123, 174, 0xC3})});
    const Climate one = Get<Climate>(Player({{G, 0, good}}), 0x900);
    CHECK(one.sunriseBegins == 6 && one.sunriseEnds == 10 && one.sunsetBegins == 16 && one.sunsetEnds == 20.5f);
    CHECK(one.changeable == 174 && one.largeMoon && one.smallMoon && one.daysPerPhase == 3);
    CHECK(one.sun == "sun.dds" && one.sunGlare == "glare.dds" && one.stars == "stars.nif");
    REQUIRE(one.weathers.size() == 3);
    CHECK(one.weathers[1].weather == 0x902 && one.weathers[1].chance == 30 && one.weathers[2].chance == -1);
    CHECK_EQ(Skipped(one.skippedFields), "MODB 1;");
    // The whole record of the plug-in counts.
    const Bytes other = PlugIn({Top("CLMT", {Record("CLMT", 0x900, Field("TNAM", Bytes{0, 0, 0, 0, 0, 0x45}))})});
    const Climate changed = Get<Climate>(Player({{G, 0, good}, {"A.esp", 1, other}}), 0x900);
    CHECK(changed.weathers.empty() && changed.sun.empty() && changed.sunsetEnds == 0);
    CHECK(!changed.largeMoon && changed.smallMoon && changed.daysPerPhase == 5);
}

TEST_CASE("weather: a region, where only the part about weather counts")
{
    const auto part = [](std::uint32_t about, std::uint8_t mark, std::uint8_t priority)
    { return Field("RDAT", Numbers(about, std::uint32_t{mark} | std::uint32_t{priority} << 8)); };
    const Bytes list = Numbers(0x901u, 35u, 0x902u, 65u);
    const Player player(
        {{G, 0,
          Made("REGN", {Field("EDID", std::string("Town")), Field("RCLR", Bytes(4)), Field("WNAM", Numbers(0x3Cu)),
                        Field("RPLI", Numbers(1024u)), Field("RPLD", Numbers(0.0f, 0.0f, 10.0f, 0.0f, 0.0f, 10.0f)),
                        Field("RPLI", Numbers(1024u)), Field("RPLD", Numbers(5.0f, 6.0f, 0x7F800000u, 0.0f)),
                        part(2, 1, 90), Field("RDOT", Bytes(52)), part(3, 1, 70), Field("RDWT", list), part(7, 0, 50),
                        Field("RDMD", Bytes(4))})}});
    const Region one = Get<Region>(player, 0x900);
    CHECK(one.world == 0x3C && one.goesBeforeOthers && one.priority == 70);
    REQUIRE(one.outlines.size() == 2 && one.outlines[0].size() == 3 && one.weathers.size() == 2);
    CHECK(one.outlines[0][1] == (Region::Point{10, 0}) && one.outlines[1].size() == 1);
    CHECK(one.weathers[1].weather == 0x902 && one.weathers[1].chance == 65);
    CHECK_EQ(Skipped(one.skippedFields), "RCLR 1;RPLI 2;RDAT 2;RDOT 1;RDMD 1;");
    // Without a list the marks of the other parts say nothing.
    const Region none = Get<Region>(Player({{G, 0, Made("REGN", {part(2, 1, 90), Field("RDOT", Bytes(52))})}}), 0x900);
    CHECK(none.weathers.empty() && !none.goesBeforeOthers && none.priority == 0);
}

TEST_CASE("weather: another kind")
{
    const Player player({{G, 0, Made("WTHR", {})}});
    Climate climate;
    Region region;
    Weather weather;
    std::string error;
    CHECK(!Read(*player, 0x900, climate, error));
    CHECK_EQ(error, "no climate 00000900");
    CHECK(!Read(*player, 0x900, region, error));
    CHECK_EQ(error, "no region 00000900");
    CHECK(!Read(*player, 0x999, weather, error));
    CHECK_EQ(error, "no weather 00000999");
}

TEST_CASE("weather: fields of any length with any bytes")
{
    std::uint32_t state = 1;
    const auto any = [&](std::uint32_t below)
    {
        state = state * 1664525 + 1013904223;
        return (state >> 8) % below;
    };
    const std::string kinds[] = {"WTHR", "CLMT", "REGN"};
    const std::string names[] = {"EDID", "CNAM", "DNAM", "MODL", "NAM0", "FNAM", "HNAM", "DATA", "SNAM",
                                 "WLST", "GNAM", "TNAM", "WNAM", "RPLD", "RDAT", "RDWT", "ABCD"};
    std::uint32_t wrong = 0;
    for (int round = 0; round < 6000; ++round)
    {
        const std::string& kind = kinds[any(3)];
        std::vector<Bytes> fields;
        for (std::uint32_t i = any(12); i > 0; --i)
        {
            Bytes bytes(any(4) == 0 ? any(200) : any(5) * 4);
            for (std::uint8_t& one : bytes)
                one = static_cast<std::uint8_t>(any(3) == 0 ? 0xFF : any(256));
            if (bytes.size() >= 8 && any(2) == 0)
                bytes[0] = 3, bytes[1] = bytes[2] = bytes[3] = 0;
            fields.push_back(Field(names[any(17)], bytes));
        }
        const Player player({{G, 0, Made(kind, fields)}});
        Weather weather;
        Climate climate;
        Region region;
        std::string error;
        wrong += Read(*player, 0x900, weather, error) != (kind == "WTHR");
        wrong += Read(*player, 0x900, climate, error) != (kind == "CLMT");
        wrong += Read(*player, 0x900, region, error) != (kind == "REGN");
        for (const float one : {weather.fogNearByDay, weather.fogFarByDay, weather.fogNearByNight,
                                weather.fogFarByNight, weather.eye[0], weather.eye[13], climate.sunsetEnds})
            wrong += !std::isfinite(one);
        for (const auto& outline : region.outlines)
            for (const Region::Point& point : outline)
                wrong += !std::isfinite(point[0]) || !std::isfinite(point[1]);
    }
    CHECK_EQ(wrong, 0u);
}
