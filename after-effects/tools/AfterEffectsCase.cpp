// Draws the recorded steps of the describing side on the graphics card, for compare_cases.py to judge.
//     after_effects_case draw INPUT RESULT
//         INPUT is what compare_cases.py makes of a case: `effect`, `numbers`, `made` as a list of width and height,
//         and each picture as `width`, `height` and a `file` of plain floats, four a pixel. RESULT: all that was drawn,
//         four floats a pixel.
//     after_effects_case points POINTS RESULT
//         The single points of light.json, group by group in the order of GROUPS below, four floats each.
//     after_effects_case time WIDTH HEIGHT
//         The time on the card for each step.
#include "Recording.h"
#include "Steps.h"

#include <cstdio>
#include <map>

using namespace septim::after_effects;
using namespace recording;
using steps::Step;

namespace
{
const char* const GROUPS[] = {"night sight",        "average", "bright part", "mix", "older bright part", "hit",
                              "hit, after a while", "menu",    "local map"};

using Pictures = std::map<std::string, card::Picture>;

const Eye& EyeOf(const json::Value& n) { return n["inside"].number != 0 ? INSIDE : OUTSIDE; }

struct Drawing
{
    card::Card& card;
    std::uint32_t width, height;
    std::string error;

    template <class T>
    card::Picture operator()(const char* pixel, const T& numbers, std::vector<const card::Picture*> of)
    {
        return steps::Draw(card, width, height, Step(pixel, numbers, of), error);
    }
};

// One step, or the two of a blur. The pictures have the names of the page.
card::Picture DrawStep(Drawing& draw, const std::string& effect, const json::Value& n, Pictures& p, const Where& where)
{
    const card::Picture& picture = p["picture"];
    if (effect == "night sight")
        return draw("night_sight.frag", where, {&picture});
    if (effect == "brightness")
    {
        Four average = {0, 0, 0, 1};
        Fill(average, n["average"]);
        const card::Picture used = OneDot(average);
        return draw("brightness_glow.frag", BrightnessNumbers{where, EyeOf(n).upTo}, {&picture, &used, &p["glow"]});
    }
    if (effect == "bright part")
    {
        BrightPartNumbers numbers;
        numbers.where = where;
        SetBrightPart(numbers, EyeOf(n), n["glow more"].number > 0 ? n["glow more"].Float() : 1);
        return draw("bright_part.frag", numbers, {&picture});
    }
    if (effect == "older bright part")
        return draw("older_bright_part.frag", OlderBrightPartNumbers{where, n["glow more"].Float()}, {&picture});
    if (effect == "add")
        return draw("older_glow.frag", where, {&picture, &p["glow"]});
    if (effect == "menu")
        return draw("menu.frag", MenuNumbers{where, n["share"].Float()}, {&picture});
    if (effect == "hit")
    {
        HitNumbers numbers;
        numbers.where = where;
        Hit hit;
        hit.shift = n["shift"].Float();
        hit.blur = n["blur"].Float();
        SetHit(numbers, hit, n["turned"].Float());
        return draw("hit.frag", numbers, {&picture, &p["blurred"]});
    }
    Blur blur;
    if (effect == "glow")
    {
        SetGlow(blur, EyeOf(n));
        blur.where = where;
        const card::Picture across = draw("blur.frag", blur.Across(), {&picture});
        return draw("blur.frag", blur.Down(), {&across});
    }
    if (n["of the picture"].Float() > 0.04f)
        SetOlderBlur(blur);
    else
        SetHitBlur(blur);
    blur.where = where;
    if (effect == "blur across")
        return draw("blur.frag", blur.Across(), {&picture});
    const card::Picture down = draw("blur.frag", blur.Down(), {&picture});
    return effect == "blur down" ? down : draw("blur.frag", blur.Across(), {&down});
}

int DrawOne(card::Card& card, const char* from, const char* to)
{
    json::Value c;
    if (!json::Reader::Read(Load(from), c))
        return Fail("no input");
    Pictures pictures;
    const json::Value& all = c["pictures"];
    for (std::size_t i = 0; i < all.names.size(); ++i)
    {
        const std::string bytes = Load(all.list[i]["file"].text);
        std::vector<float> four(bytes.size() / 4);
        std::memcpy(four.data(), bytes.data(), four.size() * 4);
        pictures[all.names[i]] = steps::PictureOf(Whole(all.list[i]["width"]), Whole(all.list[i]["height"]), four);
    }
    Drawing draw{card, Whole(c["made"].list.at(0)), Whole(c["made"].list.at(1)), ""};
    Where where(draw.width, draw.height);
    Fill(where.begin, c["begin"]);
    const std::vector<float> four = steps::Floats(DrawStep(draw, c["effect"].text, c["numbers"], pictures, where));
    if (four.empty())
        return Fail(draw.error);
    return Save(to, four) ? 0 : Fail("cannot write");
}

int AllPoints(card::Card& card, const char* from, const char* to)
{
    json::Value all;
    if (!json::Reader::Read(Load(from), all))
        return Fail("no light.json");
    std::vector<float> result;
    for (const char* const name : GROUPS)
    {
        const std::string group = name;
        for (const json::Value& p : all[name].list)
        {
            const auto dot = [&](const char* of)
            {
                Four four = {0, 0, 0, 1};
                Fill(four, p[of]);
                if (group == "older bright part")
                    four[3] = p["alpha"].Float();
                return OneDot(four);
            };
            Drawing draw{card, 1, 1, ""};
            Pictures pictures;
            pictures["picture"] = dot("picture");
            card::Picture out;
            if (group == "hit, after a while")
            {
                Hit hit;
                hit.shift = p["shift at the start"].Float();
                hit.blur = p["blur at the start"].Float();
                hit.Pass(p["seconds"].Float());
                result.insert(result.end(), {hit.shift, hit.blur, 0, 0});
                continue;
            }
            if (group == "average")
            {
                const card::Picture now = dot("picture average"), was = dot("was");
                AverageNumbers numbers;
                numbers.left = p["was"].list.empty() ? 0 : AverageLeft(EyeOf(p), p["seconds"].Float());
                out = draw("average.frag", numbers, {&now, &was});
            }
            else if (group == "local map")
            {
                std::vector<float> nine;
                for (const json::Value& one : p["line picture, 3 x 3 with alpha"].list)
                    for (const json::Value& x : one.list)
                        nine.push_back(x.Float());
                const card::Picture lines = steps::PictureOf(3, 3, nine), paper = dot("paper");
                draw.width = draw.height = 3;
                out = draw("local_map.frag", Where(3, 3), {&pictures["picture"], &lines, &paper});
                if (!out.bytes.empty())
                    out.bytes.erase(out.bytes.begin(), out.bytes.begin() + 4 * 16); // The one in the middle.
            }
            else if (group == "hit")
            {
                // Which places it reads, the cases tell. Here both have been read, and only their mean is left to see.
                Four one = {0, 0, 0, 1}, other = {};
                float at[2] = {};
                Fill(one, p["first picture"]);
                Fill(other, p["second picture"]);
                for (std::size_t k = 0; k < 3; ++k)
                    one[k] = (one[k] + other[k]) / 2;
                pictures["picture"] = OneDot(one);
                pictures["blurred"] = dot("blurred picture");
                Fill(at, p["place"]);
                Where where;
                where.begin[0] = at[0];
                where.begin[1] = at[1];
                out = DrawStep(draw, "hit", p, pictures, where);
            }
            else
            {
                pictures["glow"] = dot("glow");
                out = DrawStep(draw, group == "mix" ? "brightness" : group, p, pictures, Where(1, 1));
            }
            const std::vector<float> four = steps::Floats(out);
            if (four.empty())
                return Fail(draw.error);
            result.insert(result.end(), four.begin(), four.begin() + 4);
        }
    }
    return Save(to, result) ? 0 : Fail("cannot write");
}

int Times(card::Card& card, std::uint32_t width, std::uint32_t height)
{
    const auto grey = [](std::uint32_t w, std::uint32_t h)
    { return steps::PictureOf(w, h, std::vector<float>(std::size_t{w} * h * 4, 0.3f)); };
    const card::Picture whole = grey(width, height), small = grey(SMALL, SMALL), sixteen = grey(16, 16),
                        one = grey(1, 1);
    bool good = true;
    const auto time = [&](const char* name, std::uint32_t w, std::uint32_t h, const Step& step)
    {
        // Many in a pass: one alone is too short for the clock.
        constexpr std::size_t TIMES = 20;
        card::Spent spent;
        std::string error;
        if (!card.TimeAll(w, h, std::vector<card::Draw>(TIMES, step.draw), spent, error))
        {
            std::fprintf(stderr, "%s: %s\n", name, error.c_str());
            good = false;
            return;
        }
        std::printf("%-34s %5u x %-5u %8.1f microseconds\n", name, w, h, spent.card / TIMES / 1000);
    };
    const Where all(width, height), little(SMALL, SMALL);
    time("night sight", width, height, Step("night_sight.frag", all, {&whole}));
    time("smaller", SMALL, SMALL, Step("smaller.frag", little, {&whole}));
    time("smaller, to 16", 16, 16, Step("smaller.frag", Where(16, 16), {&small}));
    time("smaller, to 1", 1, 1, Step("smaller.frag", Where(1, 1), {&sixteen}));
    time("average", 1, 1, Step("average.frag", AverageNumbers(), {&one, &one}));
    time("brightness", width, height, Step("brightness.frag", BrightnessNumbers{all, 1}, {&whole, &one}));
    time("brightness with glow", width, height,
         Step("brightness_glow.frag", BrightnessNumbers{all, 1}, {&whole, &one, &small}));
    BrightPartNumbers part;
    part.where = little;
    time("bright part", SMALL, SMALL, Step("bright_part.frag", part, {&small}));
    Blur blur;
    SetGlow(blur, OUTSIDE);
    blur.where = little;
    time("blur of the glow, one way", SMALL, SMALL, Step("blur.frag", blur, {&small}));
    SetHitBlur(blur);
    time("blur of a hit, one way", SMALL, SMALL, Step("blur.frag", blur, {&small}));
    time("older glow, adding", width, height, Step("older_glow.frag", all, {&whole, &small}));
    HitNumbers hit;
    hit.where = all;
    SetHit(hit, BY_WEAPON, 30);
    time("hit", width, height, Step("hit.frag", hit, {&whole, &small}));
    time("menu", width, height, Step("menu.frag", MenuNumbers{all, 1}, {&whole}));
    time("local map", SMALL, SMALL, Step("local_map.frag", little, {&small, &small, &small}));
    return good ? 0 : 1;
}
} // namespace

int main(int count, char** words)
{
    const std::string what = count == 4 ? words[1] : "";
    std::string error;
    const auto card = card::Card::Find(SHADERS_COMPILED, error);
    if (!card)
        return Fail(error);
    if (what == "draw")
        return DrawOne(*card, words[2], words[3]);
    if (what == "points")
        return AllPoints(*card, words[2], words[3]);
    if (what == "time")
    {
        const int width = std::atoi(words[2]), height = std::atoi(words[3]);
        if (width > 0 && height > 0 && width <= 16384 && height <= 16384)
            return Times(*card, static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height));
    }
    return Fail("after_effects_case draw INPUT RESULT, points POINTS RESULT, or time WIDTH HEIGHT");
}
