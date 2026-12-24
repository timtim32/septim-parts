// draws_compare FOLDER: gives the part the draws of the game that the describing side recorded, holds the outcome to
// its totals, and says how long a draw takes. FOLDER holds settings.csv, reading.csv, rows.json and totals.json.
#include "Json.h"
#include "septim/draws/Draws.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <tuple>

using namespace septim::draws;

namespace
{
std::string Load(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}

using Row = std::map<std::string, std::string>;

std::vector<std::string> Cells(const std::string& line)
{
    std::vector<std::string> cells(1);
    bool quoted = false;
    for (const char c : line)
        if (c == '"')
            quoted = !quoted;
        else if (c == ',' && !quoted)
            cells.emplace_back();
        else if (c != '\r')
            cells.back() += c;
    return cells;
}

std::vector<Row> Table(const std::string& path)
{
    std::istringstream text(Load(path));
    std::string line;
    std::getline(text, line);
    const std::vector<std::string> names = Cells(line);
    std::vector<Row> rows;
    while (std::getline(text, line))
    {
        const std::vector<std::string> cells = Cells(line);
        rows.emplace_back();
        for (std::size_t i = 0; i < cells.size() && i < names.size(); ++i)
            rows.back()[names[i]] = cells[i];
    }
    return rows;
}

int unknown = 0; // Words that are not known here.

template <typename T> T Word(const std::string& text, const std::vector<std::pair<const char*, T>>& words)
{
    for (const auto& w : words)
        if (text == w.first)
            return w.second;
    std::printf("unknown: \"%s\"\n", text.c_str());
    ++unknown;
    return words[0].second;
}

Compare CompareOf(const std::string& text)
{
    return Word<Compare>(text, {{"nearer or same", Compare::BelowOrSame},
                                {"same", Compare::Same},
                                {"above", Compare::Above},
                                {"at or above", Compare::AboveOrSame},
                                {"always", Compare::Always}});
}

// Such as "alpha x new, add, 1 - alpha x there".
Mix MixOf(const std::string& text)
{
    const std::string to = " x new, add, ", end = " x there";
    const std::size_t at = text.find(to);
    if (at == std::string::npos || text.size() < at + to.size() + end.size())
    {
        ++unknown;
        return {};
    }
    const std::vector<std::pair<const char*, Factor>> factors{{"0", Factor::Zero},
                                                              {"1", Factor::One},
                                                              {"alpha", Factor::NewAlpha},
                                                              {"1 - alpha", Factor::OneMinusNewAlpha},
                                                              {"colour there", Factor::There}};
    const std::size_t from = at + to.size();
    return {Word(text.substr(0, at), factors), Word(text.substr(from, text.size() - from - end.size()), factors),
            Join::Add};
}

Mark MarkOf(const std::string& text, const std::string& when)
{
    const std::size_t at = text.find(when + " ") + when.size() + 1;
    return Word<Mark>(text.substr(at, text.find_first_of(",;", at) - at),
                      {{"keep", Mark::Keep}, {"one more", Mark::OneMore}});
}

Settings SettingsOf(Row r)
{
    Settings s;
    s.mixes = r["mixing"] != "off";
    if (s.mixes)
    {
        s.colour = MixOf(r["mixing"]);
        s.alpha = r["mixing of alpha"] == "as colour" ? s.colour : MixOf(r["mixing of alpha"]);
    }
    s.testsDepth = r["depth test"] != "off";
    if (s.testsDepth)
        s.depth = CompareOf(r["depth test"]);
    s.writesDepth = r["depth written"] == "yes";
    s.drawn = Word<Sides>(r["back sides"], {{"left out", Sides::Front}, {"drawn", Sides::Both}});
    const std::string cut = r["cut-out"];
    s.cutsOut = cut != "off";
    if (s.cutsOut)
        s.alphaStays = Word<Compare>(cut, {{"alpha above cut-off", Compare::Above},
                                           {"alpha at or above cut-off", Compare::AboveOrSame},
                                           {"alpha same as cut-off", Compare::Same}});
    s.channels = Word<std::uint8_t>(r["channels written"], {{"none", std::uint8_t{0}},
                                                            {"a", std::uint8_t{ALPHA}},
                                                            {"rgb", std::uint8_t{COLOUR}},
                                                            {"rgba", std::uint8_t{ALL}}});
    const std::string stencil = r["stencil"];
    s.stencil.on = stencil != "off";
    if (s.stencil.on)
    {
        const std::size_t with = stencil.find(" with ");
        s.stencil.compare = CompareOf(stencil.substr(5, with - 5));
        s.stencil.number = static_cast<std::uint8_t>(std::stoi(stencil.substr(with + 6)));
        s.stencil.reads = static_cast<std::uint8_t>(std::stoi(stencil.substr(stencil.find("mask ") + 5)));
        s.stencil.writes = static_cast<std::uint8_t>(std::stoi(stencil.substr(stencil.find("written ") + 8)));
        s.stencil.fails = MarkOf(stencil, "on failure");
        s.stencil.passes = MarkOf(stencil, "on success");
        s.stencil.behind = MarkOf(stencil, "behind");
    }
    s.cutByPlane = r["cut by a plane"] == "yes";
    return s;
}

// The recorded sets, with one number for those that differ only in how a channel mixes that is not written. The totals
// have two numbers for them.
std::vector<std::uint32_t> Joined(const std::vector<Row>& rows)
{
    std::vector<std::uint32_t> numbers;
    std::map<Row, std::uint32_t> seen;
    for (Row r : rows)
    {
        const std::string channels = r["channels written"];
        if (r["mixing of alpha"] == "as colour")
            r["mixing of alpha"] = r["mixing"];
        if (channels == "rgb" || channels == "none")
            r["mixing of alpha"].clear();
        if (channels == "a" || channels == "none")
            r["mixing"].clear();
        for (auto& cell : r)
            if (cell.first != "mixing" && cell.first != "mixing of alpha" && cell.first != "depth test" &&
                cell.first != "depth written" && cell.first != "back sides" && cell.first != "cut-out" &&
                cell.first != "channels written" && cell.first != "stencil" && cell.first != "cut by a plane")
                cell.second.clear(); // Its number, and how often it was there.
        numbers.push_back(seen.emplace(r, static_cast<std::uint32_t>(seen.size())).first->second);
    }
    return numbers;
}

Reading ReadingOf(Row r)
{
    const std::vector<std::pair<const char*, Reach>> reaches{{"repeat", Reach::Repeat}, {"edge", Reach::Edge}};
    const std::vector<std::pair<const char*, Filter>> filters{
        {"off", Filter::Off}, {"nearest", Filter::Nearest}, {"linear", Filter::Linear}};
    return {Word(r["across"], reaches), Word(r["down"], reaches), Word(r["deep"], reaches), Word(r["larger"], filters),
            Word(r["smaller"], filters), Word(r["between sizes"], filters), std::stof(r["bias"])};
}

std::uint32_t Whole(const json::Value& v) { return static_cast<std::uint32_t>(v.number); }

struct One
{
    std::uint32_t set = 0; // As recorded.
    std::string pass;
    Pass into;
    Order order;
    std::vector<Picture> pictures;
};

// What the card should hold after a draw.
using Pictures = std::map<std::uint32_t, std::pair<std::uint32_t, std::uint32_t>>;

Pictures PicturesOf(const Order& o, const Told& t)
{
    Pictures all;
    for (std::uint32_t p = 0; p < PLACES; ++p)
        if ((o.reads >> p & 1) != 0)
            all[p] = {t.pictures[p], t.readings[p]};
    return all;
}

using Look = std::tuple<std::uint32_t, std::uint32_t, std::int64_t, Pictures>; // Shaders, settings, cut-off, pictures.

struct Counts
{
    std::set<Look> looks;
    std::set<std::uint32_t> sets;
    std::uint32_t lookChanges = 0, setChanges = 0;
    Look last;

    void Add(const Look& look, bool starts)
    {
        looks.insert(look);
        sets.insert(std::get<1>(look));
        lookChanges += !starts && look != last;
        setChanges += !starts && std::get<1>(look) != std::get<1>(last);
        last = look;
    }
};

double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
} // namespace

int main(int argc, char** argv)
{
    json::Value rows, totals;
    const std::string folder = argc == 2 ? argv[1] : "";
    if (argc != 2 || !json::Reader::Read(Load(folder + "/rows.json"), rows) ||
        !json::Reader::Read(Load(folder + "/totals.json"), totals))
    {
        std::printf("draws_compare FOLDER\n");
        return 2;
    }
    std::vector<Settings> settings;
    const std::vector<Row> sets = Table(folder + "/settings.csv");
    for (const Row& r : sets)
        settings.push_back(SettingsOf(r));
    const std::vector<std::uint32_t> joined = Joined(sets);
    std::vector<Reading> readings;
    for (const Row& r : Table(folder + "/reading.csv"))
        readings.push_back(ReadingOf(r));

    int wrong = 0;
    Draws all;
    std::vector<One> everything;
    std::string error;
    for (std::size_t c = 0; c < rows.list.size(); ++c)
    {
        std::vector<One> draws;
        for (const json::Value& v : rows.list[c].list)
        {
            One d;
            d.pass = v["pass"].text;
            // Each window has a number of its own, so it stands for the picture.
            d.into.picture = 1000000 + Whole(v["into"]);
            d.order.vertexShader = d.order.pixelShader = Whole(v["shaders"]);
            d.set = Whole(v["settings"]);
            d.order.settings = settings.at(d.set);
            d.order.cutOff = Whole(v["cut-off"]);
            for (const json::Value& p : v["pictures"].list)
            {
                d.pictures.push_back({static_cast<std::uint8_t>(p.list[0].number), Whole(p.list[1]), NONE,
                                      readings.at(Whole(p.list[2]))});
                d.order.reads = static_cast<std::uint16_t>(d.order.reads | 1U << Whole(p.list[0]));
            }
            d.order.mesh = {Whole(v["mesh"]), v["triangles"].text == "strip", Whole(v["count"]), Whole(v["first"]),
                            static_cast<std::int32_t>(v["base"].number)};
            const std::vector<json::Value>& cut = v["cut"].list;
            d.order.cuts = cut.size() == 4;
            if (d.order.cuts)
                d.order.cut = {Whole(cut[0]), Whole(cut[1]), Whole(cut[2]), Whole(cut[3])};
            draws.push_back(d);
        }
        for (One& d : draws)
        {
            d.order.pictures = d.pictures.data();
            d.order.pictureCount = static_cast<std::uint32_t>(d.pictures.size());
        }

        // Differences between draws in the same pass, counted as in totals.json, and what the part calls new.
        const char* const names[] = {"look", "shaders", "settings", "cut-off", "pictures", "mesh"};
        std::uint32_t differs[6] = {}, told[6] = {};
        std::set<Look> looks;
        std::set<std::uint32_t> used;
        // Of the settings and looks, once as the totals count them and once with those that do the same joined.
        Counts counted, expected;
        std::vector<std::pair<std::uint32_t, Pictures>> results;
        int bad = 0;
        const One* last = nullptr;
        struct
        {
            std::uint32_t shaders = NONE, settings = NONE, cutOff = NONE, mesh = NONE;
            Rectangle cut;
            Pictures pictures;
        } card;
        all = Draws();
        for (const One& d : draws)
        {
            const bool starts =
                last == nullptr || last->pass != d.pass || last->into.picture != d.into.picture;
            if (starts)
                all.Forget();
            all.Begin(d.into);
            Told t;
            if (!all.Add(d.order, t, error))
            {
                std::printf("refused: %s\n", error.c_str());
                ++bad;
                continue;
            }
            const Pictures pictures = PicturesOf(d.order, t);
            const bool cutsOut = d.order.settings.cutsOut;
            looks.insert({d.order.vertexShader, t.settings, cutsOut ? std::int64_t{d.order.cutOff} : -1, pictures});
            used.insert(t.settings);
            const std::int64_t cutOff = cutsOut ? std::int64_t{d.order.cutOff} : -1;
            counted.Add({d.order.vertexShader, d.set, cutOff, pictures}, starts);
            expected.Add({d.order.vertexShader, joined.at(d.set), cutOff, pictures}, starts);
            if (!starts)
            {
                const bool other[] = {last->order.vertexShader != d.order.vertexShader,
                                      results.back().first != t.settings,
                                      last->order.settings.cutsOut != cutsOut ||
                                          (cutsOut && last->order.cutOff != d.order.cutOff),
                                      results.back().second != pictures, last->order.mesh.mesh != d.order.mesh.mesh};
                const bool anew[] = {(t.anew & SHADERS) != 0, (t.anew & SETTINGS) != 0, (t.anew & CUT_OFF) != 0,
                                     t.newPictures != 0, (t.anew & MESH) != 0};
                differs[0] += other[0] || other[1] || other[2] || other[3];
                told[0] += anew[0] || anew[1] || anew[2] || anew[3];
                for (int i = 0; i < 5; ++i)
                {
                    differs[i + 1] += other[i];
                    told[i + 1] += anew[i];
                }
            }
            else
                card = {};

            // A card that takes only what is called new holds the whole order.
            if ((t.anew & SHADERS) != 0)
                card.shaders = d.order.vertexShader;
            if ((t.anew & SETTINGS) != 0)
                card.settings = t.settings;
            if ((t.anew & CUT_OFF) != 0)
                card.cutOff = d.order.cutOff;
            if ((t.anew & MESH) != 0)
                card.mesh = d.order.mesh.mesh;
            if ((t.anew & CUT) != 0)
                card.cut = d.order.cut;
            for (const auto& p : pictures)
                if ((t.newPictures >> p.first & 1) != 0)
                    card.pictures[p.first] = p.second;
            bad += card.shaders != d.order.vertexShader || card.settings != t.settings ||
                   (cutsOut && card.cutOff != d.order.cutOff) || card.mesh != d.order.mesh.mesh ||
                   (d.order.cuts && (card.cut.left != d.order.cut.left || card.cut.top != d.order.cut.top ||
                                     card.cut.wide != d.order.cut.wide || card.cut.high != d.order.cut.high));
            for (const auto& p : pictures)
                bad += card.pictures[p.first] != p.second;
            results.emplace_back(t.settings, pictures);
            last = &d;
        }

        // In another order each draw gets the same.
        if (bad == 0)
        {
            std::vector<std::size_t> mixed(draws.size());
            for (std::size_t i = 0; i < mixed.size(); ++i)
                mixed[i] = i;
            std::shuffle(mixed.begin(), mixed.end(), std::mt19937(1));
            for (const std::size_t i : mixed)
            {
                Told t;
                all.Begin(draws[i].into);
                bad += !all.Add(draws[i].order, t, error) || t.settings != results[i].first ||
                       PicturesOf(draws[i].order, t) != results[i].second;
            }
        }

        const json::Value& want = totals[rows.names[c]]["rows in rows.json"];
        bad += counted.looks.size() != Whole(want["looks"]) || counted.sets.size() != Whole(want["sets of settings"]) ||
               counted.lookChanges != Whole(want["changes"]["look"]) ||
               counted.setChanges != Whole(want["changes"]["settings"]);
        bad += looks.size() != expected.looks.size() || used.size() != expected.sets.size() ||
               differs[0] != expected.lookChanges || differs[2] != expected.setChanges;
        std::printf("%-10s %4zu draws, %3zu looks, %2zu sets; changes counted, told:", rows.names[c].c_str(),
                    draws.size(), looks.size(), used.size());
        for (int i = 0; i < 6; ++i)
        {
            bad += (i != 0 && i != 2 && differs[i] != Whole(want["changes"][names[i]])) || told[i] > differs[i];
            std::printf(" %s %u, %u;", names[i], differs[i], told[i]);
        }
        std::printf(" %d wrong\n", bad);
        wrong += bad;
        everything.insert(everything.end(), draws.begin(), draws.end());
    }

    for (One& d : everything)
        d.order.pictures = d.pictures.data();
    double best = 1e9;
    std::uint32_t sum = 0;
    all = Draws();
    for (int round = 0; round < 300; ++round)
    {
        const double begin = Now();
        for (const One& d : everything)
        {
            Told t;
            all.Begin(d.into);
            all.Add(d.order, t, error);
            sum += t.settings;
        }
        best = std::min(best, Now() - begin);
    }
    std::printf("%zu draws, %zu sets, %zu ways of reading, %.1f ns a draw (%u)\n", everything.size(),
                all.AllSettings().size(), all.AllReadings().size(), best * 1e9 / static_cast<double>(everything.size()),
                sum % 10);
    return wrong + unknown > 0 ? 1 : 0;
}
