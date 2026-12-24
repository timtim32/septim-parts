// store_replay FOLDER: gives the store what the describing side recorded in the running game: story.json, totals.json
// and frames.json. Each number below is that of a test in its page. The recordings are not in this repository.
#include "Json.h"
#include "Table.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>

using namespace septim::picture_store;

namespace
{
int bad = 0;

void Say(bool good, const std::string& text)
{
    bad += !good;
    std::printf("%s %s\n", good ? "good " : "WRONG", text.c_str());
}

std::string Mb(std::uint64_t bytes) { return std::to_string(bytes / 1000000) + " MB"; }

Kind KindOf(const std::string& name)
{
    static const struct
    {
        const char* name;
        std::uint8_t bytes;
        bool blocks;
    } kinds[] = {{"DXT1", 8, true},
                 {"DXT3", 16, true},
                 {"DXT5", 16, true},
                 {"2 x 8 bits", 2, false},
                 {"4 x 8 bits", 4, false},
                 {"4 x 8 bits, no alpha", 4, false},
                 {"5, 6 and 5 bits", 2, false},
                 {"1 x 8 bits", 1, false},
                 {"1 x 8 bits, alpha", 1, false},
                 {"2 x 8 bits, signed", 2, false},
                 {"1 x 16 bits", 2, false},
                 {"depth 24 bits, stencil 8 bits", 4, false},
                 {"4 x 16 bits", 8, false},
                 {"4 x 16 bits float", 8, false},
                 {"1 x 32 bits float", 4, false},
                 {"4 x 32 bits float", 16, false},
                 {"3 x 8 bits", 3, false}};
    std::uint32_t number = 1;
    for (const auto& k : kinds)
    {
        if (name == k.name)
            return {number, k.bytes, k.blocks};
        ++number;
    }
    std::fprintf(stderr, "unknown kind: %s\n", name.c_str());
    std::exit(1);
}

enum class What
{
    There,
    Make,
    Open,
    Close,
    Drop,
    NewWindow
};

struct Row
{
    What what;
    std::uint64_t frame;
    std::uint32_t picture; // Its number in the recording; 0 when the game was refused.
    Shape shape;
    bool target, file;
    std::uint32_t part;
    bool drawn; // `last` holds something.
    std::uint64_t last;
    std::uint64_t bytes;
};

Shape ShapeOf(const json::Value& v)
{
    return {static_cast<std::uint32_t>(v["size"].list.at(0).number),
            static_cast<std::uint32_t>(v["size"].list.at(1).number), KindOf(v["kind"].text),
            static_cast<std::uint32_t>(v["sizes"].number), static_cast<std::uint32_t>(v["sides"].number)};
}

std::vector<Row> RowsOf(const json::Value& story)
{
    std::vector<Row> rows;
    for (const json::Value& v : story.list)
    {
        static const std::map<std::string, What> names = {{"there", What::There}, {"make", What::Make},
                                                          {"open", What::Open},   {"close", What::Close},
                                                          {"drop", What::Drop},   {"new window", What::NewWindow}};
        const auto name = names.find(v["do"].text);
        if (name == names.end())
            continue;
        Row r{};
        r.what = name->second;
        r.frame = static_cast<std::uint64_t>(v["frame"].number);
        r.picture = static_cast<std::uint32_t>(v["picture"].number);
        r.part = static_cast<std::uint32_t>(v["size number"].number);
        r.drawn = v["last drawn with"].kind == json::Value::Kind::Number;
        r.last = static_cast<std::uint64_t>(v["last drawn with"].number);
        if (r.what == What::NewWindow)
        {
            r.shape.width = static_cast<std::uint32_t>(v["window"].list.at(0).number);
            r.shape.height = static_cast<std::uint32_t>(v["window"].list.at(1).number);
        }
        if (r.what == What::There || r.what == What::Make)
        {
            r.shape = ShapeOf(v);
            const std::string& from = v["from"].text;
            r.target = from == "drawn into" || from == "depth";
            // The recording does not say where a picture that was there already came from. By the answer of the
            // describing side it is a file with more than one size, or DXT; but a DXT5 of 32 x 32 with one size is a
            // face, which the game makes.
            const bool face = v["kind"].text == "DXT5" && r.shape.width == 32 && r.shape.height == 32;
            r.file = from.compare(0, 4, "file") == 0 ||
                     (from == "there already" && (r.shape.sizes > 1 || (r.shape.kind.blocks && !face)));
            r.bytes = static_cast<std::uint64_t>(v["bytes"].number);
        }
        rows.push_back(r);
    }
    return rows;
}

struct Options
{
    std::uint64_t room = std::uint64_t{8} << 30;
    std::uint64_t late = 0;    // So many frames later the card is done.
    bool followWindow = false; // Targets as large as the window are asked for as such, and all go with NewWindow.
};

struct Outcome
{
    Totals totals{};
    std::uint64_t mostWanted = 0, mostOnCard = 0, orders = 0, refused = 0;
    std::vector<Shape> targetsMade;      // After the last new window.
    std::set<std::uint32_t> targetsLeft; // Of the recording.
    std::map<std::uint32_t, Id> ids;
};

// One of the recordings, with a stand-in for the card that watches every step (Table.h).
Outcome Play(const std::string& name, const std::vector<Row>& rows, const Options& o)
{
    // In which frames a picture was drawn with is known only at its end, and when it is opened.
    std::map<std::uint64_t, std::vector<std::uint32_t>> draws;
    std::uint64_t lastFrame = 0;
    for (const Row& r : rows)
    {
        lastFrame = std::max(lastFrame, r.frame);
        if (r.drawn && r.last <= r.frame) // Otherwise it was in the recording before this one.
            draws[r.last].push_back(r.picture);
    }
    std::uint32_t window[2] = {1280, 720};
    Outcome out;
    Store store(o.room, window[0], window[1]);
    Table table(o.room);
    std::vector<Thing> things;
    // What is there at the start came long ago: a frame for each, so that the card has done with it.
    std::uint64_t base = 0;
    const auto carryOut = [&]
    {
        store.Take(things);
        for (const Thing& t : things)
        {
            table.Do(t);
            if (t.what == Do::Make && t.target)
                out.targetsMade.push_back(t.shape);
        }
        const Totals c = store.Count();
        out.mostWanted = std::max(out.mostWanted, c.wantedBytes);
        out.mostOnCard = std::max(out.mostOnCard, c.cardBytes);
        table.Compare(c);
    };
    const auto frame = [&](std::uint64_t n)
    {
        store.StartFrame(n);
        table.StartFrame(n);
        if (n > 1 + o.late)
        {
            table.CardDone(n - 1 - o.late);
            store.CardDone(n - 1 - o.late);
        }
        carryOut();
    };
    const auto drawAll = [&](std::uint64_t f)
    {
        const auto d = draws.find(f);
        if (d == draws.end())
            return;
        std::vector<Id> ids;
        for (const std::uint32_t p : d->second)
            if (out.ids.count(p))
                ids.push_back(out.ids[p]);
        store.DrawnWith(ids.data(), ids.size());
        carryOut();
        for (const Id id : ids)
            table.Draw(id);
    };
    std::uint64_t at = 0;
    bool started = false;
    for (const Row& r : rows)
    {
        if (r.what == What::There)
            frame(++base);
        else
        {
            if (!started)
            {
                started = true;
                base += 1;
                frame(base);
            }
            while (at < r.frame)
            {
                drawAll(at);
                frame(base + ++at);
            }
        }
        ++out.orders;
        const auto id = out.ids.find(r.picture);
        switch (r.what)
        {
        case What::There:
        case What::Make:
        {
            Given g;
            if (r.target)
            {
                Shape s = r.shape;
                // Also 5 and 3 of the old size after the change: whoever asked for those meant the window.
                const bool whole = (s.width == window[0] && s.height == window[1]) ||
                                   (s.width == 1280 && s.height == 720) || (s.width == 1024 && s.height == 768);
                if (o.followWindow && whole)
                    s.width = s.height = WINDOW;
                g = store.Borrow(s);
                out.refused += g.fault != Fault::None;
            }
            else
            {
                g = store.Want(r.shape, r.file ? From::File : From::Game);
                out.refused += !r.file && g.fault != Fault::None;
            }
            if (g.picture == NO_PICTURE)
                Say(false, name + ": no number for a picture");
            if (r.picture == 0) // The game went on without it, and so does the recording.
                store.Drop(g.picture);
            else
            {
                out.ids[r.picture] = g.picture;
                if (r.target)
                    out.targetsLeft.insert(r.picture);
            }
            break;
        }
        case What::Open:
            store.Open(id->second);
            break;
        case What::Close:
            store.Close(id->second, r.part);
            break;
        case What::Drop:
            if (r.drawn && r.last == r.frame) // It was drawn with just before.
            {
                store.DrawnWith(&id->second, 1);
                carryOut();
                table.Draw(id->second);
            }
            store.Drop(id->second);
            out.ids.erase(id);
            out.targetsLeft.erase(r.picture);
            break;
        case What::NewWindow:
            window[0] = r.shape.width;
            window[1] = r.shape.height;
            if (o.followWindow)
            {
                carryOut();
                out.targetsMade.clear();
                store.NewWindow(window[0], window[1]);
                for (const std::uint32_t p : out.targetsLeft)
                    out.ids.erase(p);
                out.targetsLeft.clear();
            }
            break;
        }
        carryOut();
    }
    out.totals = store.Count();
    if (table.over > 0)
        table.faults.push_back("pictures of 1 x 1 went over the room");
    for (const std::string& f : table.faults)
        Say(false, name + ": " + f);
    return out;
}

// The recording, but without the rows about targets that went with the window.
std::vector<Row> WithoutLost(const std::vector<Row>& rows)
{
    std::set<std::uint32_t> targets, gone;
    std::vector<Row> out;
    for (const Row& r : rows)
    {
        if (r.what == What::NewWindow)
            gone.insert(targets.begin(), targets.end());
        if (r.target)
            targets.insert(r.picture);
        if (r.what == What::Drop)
            targets.erase(r.picture);
        if (r.what != What::Drop || !gone.count(r.picture))
            out.push_back(r);
    }
    return out;
}

void Frames(const json::Value& frames)
{
    std::size_t passes = 0, refused = 0, wrong = 0, noticed = 0, changed = 0;
    for (const json::Value& ways : frames.list)
        for (const json::Value& way : ways.list)
        {
            Store store(std::uint64_t{8} << 30, 1280, 720);
            store.StartFrame(1);
            std::map<std::string, Id> ids;
            const json::Value& pictures = way["pictures"];
            for (std::size_t i = 0; i < pictures.names.size(); ++i)
                if (!pictures.list[i]["size"].list.empty())
                    ids[pictures.names[i]] = store.Borrow(ShapeOf(pictures.list[i])).picture;
            const auto idOf = [&](const json::Value& v)
            {
                const json::Value& n = v.list.empty() ? v : v.list[0]; // With a side: [picture, side].
                if (n.kind != json::Value::Kind::Number)
                    return NO_PICTURE;
                const auto found = ids.find(std::to_string(static_cast<std::uint32_t>(n.number)));
                return found == ids.end() ? NO_PICTURE : found->second;
            };
            for (const json::Value& step : way["steps"].list)
            {
                if (step["pass"].kind == json::Value::Kind::Nothing)
                    continue;
                ++passes;
                std::vector<Id> into, reads;
                for (const json::Value& v : step["into"].list)
                    into.push_back(idOf(v));
                for (const json::Value& v : step["reads"].list)
                    reads.push_back(idOf(v));
                const Id depth = idOf(step["depth"]);
                const Fault fault = store.Pass(into.data(), into.size(), depth, reads.data(), reads.size());
                if (fault != Fault::None)
                {
                    ++refused;
                    std::printf("      %s: %s\n", step["pass"].text.c_str(), TextOf(fault));
                }
                if (into.empty() || into[0] == NO_PICTURE)
                    continue;
                ++changed;
                reads.push_back(into[0]);
                noticed +=
                    store.Pass(into.data(), into.size(), depth, reads.data(), reads.size()) == Fault::ReadsItsTarget;
            }
            wrong += ids.empty();
        }
    Say(refused == 0 && wrong == 0 && passes > 0,
        "5 frames: " + std::to_string(passes) + " passes, " + std::to_string(refused) + " refused");
    Say(noticed == changed, "5 frames: " + std::to_string(noticed) + " of " + std::to_string(changed) +
                                " passes that read their target were noticed");
}

using Clock = std::chrono::steady_clock;
double Microseconds(Clock::duration d) { return std::chrono::duration<double, std::micro>(d).count(); }

// Only the store, without the stand-in for the card. In every frame 5,000 draws with three pictures each are told, 200
// draws at a time: the recording says how many draws there are, not with which pictures.
void Time(const std::string& name, const std::vector<Row>& rows, std::uint64_t room)
{
    double order = 1e9, frameMean = 1e9, burst = 1e9;
    std::size_t orders = 0, inBurst = 0;
    std::uint64_t frames = 0;
    for (int round = 0; round < 5; ++round) // The best: other programs run on this computer too.
    {
        Store store(room, 1280, 720);
        std::vector<Thing> things;
        std::map<std::uint32_t, Id> ids;
        std::uint64_t base = 0;
        std::size_t i = 0;
        for (; i < rows.size() && rows[i].what == What::There; ++i)
        {
            store.StartFrame(++base);
            store.CardDone(base - 1);
            ids[rows[i].picture] = rows[i].target
                                       ? store.Borrow(rows[i].shape).picture
                                       : store.Want(rows[i].shape, rows[i].file ? From::File : From::Game).picture;
            store.Take(things);
        }
        std::vector<Id> drawn;
        while (drawn.size() < 15000 && !ids.empty())
            for (const auto& one : ids)
                if (drawn.size() < 15000)
                    drawn.push_back(one.second);
        Clock::duration inOrders{}, inFrames{}, most{};
        orders = 0;
        frames = 0;
        store.StartFrame(++base);
        for (std::uint64_t at = 0; i < rows.size();)
        {
            const std::size_t from = i;
            std::size_t to = i;
            while (to < rows.size() && rows[to].frame == at)
                ++to;
            // Numbers are looked up before, as a program would keep them beside its picture.
            const Clock::time_point begin = Clock::now();
            for (; i < to; ++i)
            {
                const Row& r = rows[i];
                if (r.what == What::Make)
                {
                    const Id id = r.target ? store.Borrow(r.shape).picture
                                           : store.Want(r.shape, r.file ? From::File : From::Game).picture;
                    if (r.picture == 0)
                        store.Drop(id);
                    else
                        ids[r.picture] = id;
                }
                else if (r.what == What::Open)
                    store.Open(ids[r.picture]);
                else if (r.what == What::Close)
                    store.Close(ids[r.picture], r.part);
                else if (r.what == What::Drop)
                    store.Drop(ids[r.picture]);
            }
            const Clock::duration took = Clock::now() - begin;
            inOrders += took;
            orders += to - from;
            if (took > most)
            {
                most = took;
                inBurst = to - from;
            }
            const Clock::time_point start = Clock::now();
            for (std::size_t d = 0; d < drawn.size(); d += 600)
                store.DrawnWith(&drawn[d], std::min<std::size_t>(600, drawn.size() - d));
            store.Take(things);
            store.StartFrame(++base);
            store.CardDone(base - 2);
            inFrames += Clock::now() - start;
            ++frames;
            ++at;
        }
        order = std::min(order, Microseconds(inOrders) / static_cast<double>(orders));
        burst = std::min(burst, Microseconds(most) / static_cast<double>(inBurst));
        frameMean =
            std::min(frameMean, (Microseconds(inFrames) + Microseconds(inOrders)) / static_cast<double>(frames));
    }
    std::printf("      %-5s with %s: %.3f microseconds per order (%zu orders; %.3f in the heaviest frame, %zu orders); "
                "%.4f milliseconds per frame (%llu frames)\n",
                name.c_str(), Mb(room).c_str(), order, orders, burst, inBurst, frameMean / 1000,
                static_cast<unsigned long long>(frames));
    if (room > 1000000000)
        Say(order < 1 && burst < 1 && frameMean < 100, "time: " + name);
}

bool Load(const std::string& path, json::Value& to)
{
    std::ifstream file(path, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    return file && json::Reader::Read(text.str(), to);
}
} // namespace

int main(int count, char** words)
{
    json::Value story, totals, frames;
    const std::string folder = count == 2 ? words[1] : "";
    if (!Load(folder + "/story.json", story) || !Load(folder + "/totals.json", totals) ||
        !Load(folder + "/frames.json", frames))
    {
        std::fprintf(stderr, "store_replay FOLDER, with story.json, totals.json and frames.json\n");
        return 1;
    }
    std::map<std::string, std::vector<Row>> cases;
    for (std::size_t i = 0; i < story.names.size(); ++i)
        cases[story.names[i]] = RowsOf(story.list[i]);

    for (const auto& c : cases)
    {
        std::size_t wrong = 0;
        for (const Row& r : c.second)
            wrong += (r.what == What::There || r.what == What::Make) && BytesOf(r.shape) != r.bytes;
        const Outcome o = Play(c.first, c.second, {});
        const json::Value& want = totals[c.first];
        const auto number = [&](const char* name) { return static_cast<std::uint64_t>(want[name].number); };
        // In `short` the game itself was refused pictures that do fit here, and dropped at once in this replay.
        const bool refusedThen = want["rows"]["make refused"].number > 0;
        Say(wrong == 0 && o.totals.pictures == number("pictures at the end") &&
                o.totals.wantedBytes == number("bytes at the end") &&
                (refusedThen || o.mostWanted == number("most bytes at once")) && o.refused == 0 && o.totals.waits == 0,
            "1 replay " + c.first + ": " + std::to_string(o.totals.pictures) + " pictures, " +
                Mb(o.totals.wantedBytes) + ", at most " + Mb(o.mostWanted) + ", " + std::to_string(o.refused) +
                " refused");
        Options late;
        late.late = 3;
        const Outcome l = Play(c.first, c.second, late);
        Say(l.totals.pictures == o.totals.pictures && l.totals.wantedBytes == o.totals.wantedBytes &&
                l.totals.waits == 0,
            "2 slow card " + c.first + ": at most " + Mb(l.mostOnCard) + " on the card");
    }
    for (const std::uint64_t room : {std::uint64_t{250000000}, std::uint64_t{200000000}})
        for (const std::uint64_t slow : {0, 3})
        {
            Options o;
            o.room = room;
            o.late = slow;
            const Outcome r = Play("loads", cases["loads"], o);
            Say(r.refused == 0 && r.totals.refused == 0 && r.mostOnCard <= room,
                "3 loads with " + Mb(room) + ", card " + std::to_string(slow) + " frames late: at most " +
                    Mb(r.mostOnCard) + ", " + std::to_string(r.refused) + " refused, " +
                    std::to_string(r.totals.smaller) + " smaller, " + std::to_string(r.totals.away) + " away, " +
                    std::to_string(r.totals.standIns) + " of 1 x 1, " + std::to_string(r.totals.waits) + " waits");
        }
    {
        Options o;
        o.followWindow = true;
        const Outcome r = Play("resize", WithoutLost(cases["resize"]), o);
        std::size_t old = 0;
        for (const Shape& s : r.targetsMade)
            old += s.width == 1024 && s.height == 768; // The window went to that size and back.
        Say(old == 0 && !r.targetsMade.empty(), "4 another window: " + std::to_string(r.targetsMade.size()) +
                                                    " targets made after it, " + std::to_string(old) +
                                                    " in the old size");
    }
    Frames(frames);
    Time("walk", cases["walk"], std::uint64_t{8} << 30);
    Time("loads", cases["loads"], std::uint64_t{8} << 30);
    Time("loads", cases["loads"], 250000000);
    Time("loads", cases["loads"], 200000000);
    std::printf("%d wrong\n", bad);
    return bad ? 1 : 0;
}
