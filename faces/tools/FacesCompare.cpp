// faces_compare FOLDER GAME.JSON: reads every face file of the game with the part, does the sums with one made-up
// person, and holds the outcome to what the describing side measured. Then it says how long each kind takes. FOLDER
// holds the files of the game, unpacked with tools/bsa.py; both stay outside this repository.
#include "Json.h"
#include "septim/faces/Sums.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <random>
#include <type_traits>

using namespace septim::faces;
using Values = std::vector<float>;
using Bytes = std::vector<std::uint8_t>;

namespace
{
constexpr std::uint32_t ALL = 0xFFFFFFFF;

Bytes Load(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

// SHA-256, after FIPS 180-4, as hexadecimal text.
std::string Sum(const void* data, std::size_t size)
{
    // The first 32 bits behind the point of the square and cube roots of the first primes.
    static const auto START = []
    {
        std::array<std::array<std::uint32_t, 64>, 2> roots{};
        std::size_t found = 0;
        for (std::uint32_t n = 2; found < 64; ++n)
        {
            bool prime = true;
            for (std::uint32_t d = 2; d * d <= n; ++d)
                prime = prime && n % d != 0;
            if (!prime)
                continue;
            // By halving in whole numbers, so that no rounding comes into it.
            const auto root = [n](int power)
            {
                std::uint64_t low = 0, high = std::uint64_t{1} << 37; // In 1/2^32; the largest root is below 18.
                while (high - low > 1)
                {
                    const std::uint64_t middle = (low + high) / 2;
                    // middle^power <= n x 2^(32 x power), in pieces of 32 bits.
                    std::array<std::uint64_t, 6> digits{1};
                    for (int i = 0; i < power; ++i)
                    {
                        const std::uint64_t parts[2] = {middle & 0xFFFFFFFF, middle >> 32};
                        std::array<std::uint64_t, 6> next{};
                        for (std::size_t a = 0; a < 4; ++a)
                            for (std::size_t b = 0; b < 2; ++b)
                            {
                                const std::uint64_t product = digits[a] * parts[b];
                                next[a + b] += product & 0xFFFFFFFF;
                                next[a + b + 1] += product >> 32;
                            }
                        for (std::size_t a = 0; a + 1 < next.size(); ++a)
                        {
                            next[a + 1] += next[a] >> 32;
                            next[a] &= 0xFFFFFFFF;
                        }
                        digits = next;
                    }
                    const auto whole = static_cast<std::size_t>(power);
                    const bool below = digits[whole + 1] == 0 && digits[whole] < n;
                    (below ? low : high) = middle;
                }
                return static_cast<std::uint32_t>(low);
            };
            roots[0][found] = found < 8 ? root(2) : 0;
            roots[1][found] = root(3);
            ++found;
        }
        return roots;
    }();
    std::uint32_t state[8];
    std::copy_n(START[0].begin(), 8, state);
    const auto turn = [](std::uint32_t x, int by) { return x >> by | x << (32 - by); };
    const auto block = [&](const std::uint8_t* p)
    {
        std::uint32_t w[64];
        for (std::size_t i = 0; i < 16; ++i)
            w[i] = std::uint32_t{p[i * 4]} << 24 | std::uint32_t{p[i * 4 + 1]} << 16 |
                   std::uint32_t{p[i * 4 + 2]} << 8 | p[i * 4 + 3];
        for (std::size_t i = 16; i < 64; ++i)
            w[i] = w[i - 16] + (turn(w[i - 15], 7) ^ turn(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] +
                   (turn(w[i - 2], 17) ^ turn(w[i - 2], 19) ^ w[i - 2] >> 10);
        std::uint32_t s[8];
        std::copy_n(state, 8, s);
        for (std::size_t i = 0; i < 64; ++i)
        {
            const std::uint32_t one = s[7] + (turn(s[4], 6) ^ turn(s[4], 11) ^ turn(s[4], 25)) +
                                      ((s[4] & s[5]) ^ (~s[4] & s[6])) + START[1][i] + w[i];
            const std::uint32_t two =
                (turn(s[0], 2) ^ turn(s[0], 13) ^ turn(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
            std::copy_backward(s, s + 7, s + 8);
            s[4] += one;
            s[0] = one + two;
        }
        for (std::size_t i = 0; i < 8; ++i)
            state[i] += s[i];
    };
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    std::size_t at = 0;
    for (; at + 64 <= size; at += 64)
        block(bytes + at);
    std::uint8_t end[128] = {};
    const std::size_t rest = size - at, length = rest < 56 ? 64 : 128;
    if (rest)
        std::memcpy(end, bytes + at, rest);
    end[rest] = 0x80;
    for (std::size_t i = 0; i < 8; ++i)
        end[length - 1 - i] = static_cast<std::uint8_t>(std::uint64_t{size} * 8 >> (8 * i));
    block(end);
    if (length == 128)
        block(end + 64);
    std::string text;
    for (const std::uint32_t s : state)
    {
        char hex[9];
        std::snprintf(hex, sizeof hex, "%08x", s);
        text += hex;
    }
    return text;
}
template <class T> std::string Sum(const std::vector<T>& values)
{
    return Sum(values.data(), values.size() * sizeof(T));
}

float Bits(const json::Value& value)
{
    const auto bits = static_cast<std::uint32_t>(std::strtoul(value.text.c_str(), nullptr, 16));
    float number;
    std::memcpy(&number, &bits, 4);
    return number;
}
Values Numbers(const json::Value& value)
{
    Values numbers;
    for (const json::Value& v : value.list)
        numbers.push_back(Bits(v));
    return numbers;
}
Row RowOf(const Values& numbers) { return {numbers.data(), numbers.size()}; }

int wrong = 0;
std::string current;
void Hold(bool ok, const char* what)
{
    if (!ok)
    {
        ++wrong;
        std::printf("WRONG %s: %s\n", current.c_str(), what);
    }
}

// The largest difference so far of each kind, as a part of what is allowed: one in a million of the largest number, and
// never less than 0.000001.
std::map<std::string, double> apart;
void Near(const char* what, const Values& now, const Values& then, double largest)
{
    Hold(now.size() == then.size(), what);
    double most = 0;
    for (std::size_t i = 0; i < std::min(now.size(), then.size()); ++i)
    {
        largest = std::max({largest, std::fabs(double{now[i]}), std::fabs(double{then[i]})});
        most = std::max(most, std::fabs(double{now[i]} - then[i]));
    }
    most /= std::max(largest * 1e-6, 1e-6);
    Hold(most <= 1, what);
    apart[what] = std::max(apart[what], most);
}

struct Person
{
    Values even, uneven, colour;
};

// ---- Time ----

std::map<std::string, std::vector<double>> times; // In milliseconds, the shortest of 15 tries for each file.
std::map<std::string, std::string> slowest;
template <class Work> void Time(const char* what, Work work)
{
    double best = 1e9;
    for (int i = 0; i < 15; ++i)
    {
        const auto begin = std::chrono::steady_clock::now();
        work();
        best =
            std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count());
    }
    std::vector<double>& all = times[what];
    if (all.empty() || best > *std::max_element(all.begin(), all.end()))
        slowest[what] = current;
    all.push_back(best);
}

// ---- One file ----

std::string error;

void Compare(const Bytes& bytes, const json::Value& then, const Person& person, ShapeFile& file)
{
    Hold(Read(bytes.data(), bytes.size(), file, error), "reading");
    Hold(file.points == then["points"].number, "points");
    Hold(Sum(file.scales) == then["scales"].text, "scales");
    Hold(Sum(file.steps) == then["moves"].text, "steps");
    Values points(std::size_t{file.points} * 3);
    Hold(MoveToShape(&file, RowOf(person.even), RowOf(person.uneven), points.data(), file.points), "moving");
    const json::Value& moved = then["moved"];
    for (std::size_t i = 0; i < moved.list.size(); ++i)
    {
        const std::size_t at = std::stoul(moved.names[i]) * 3;
        if (at + 3 <= points.size())
            Near("moved points", {points[at], points[at + 1], points[at + 2]}, Numbers(moved.list[i]), 0);
        else
            Hold(false, "a point that is not there");
    }
    Time("read a shape file",
         [&]
         {
             ShapeFile again;
             Read(bytes.data(), bytes.size(), again, error);
         });
    Time("move points",
         [&] { MoveToShape(&file, RowOf(person.even), RowOf(person.uneven), points.data(), file.points); });
}

void Compare(const Bytes& bytes, const json::Value& then, const Person& person, ColourFile& file)
{
    Hold(Read(bytes.data(), bytes.size(), file, error, ALL), "reading");
    const std::size_t places = std::size_t{file.rows} * file.columns;
    Hold(static_cast<double>(places) == then["pixels"].number, "places");
    Hold(Sum(file.scales) == then["scales"].text, "scales");
    Hold(Sum(file.colours) == then["colours"].text, "colours");
    Hold(Read(bytes.data(), bytes.size(), file, error), "reading the first directions");
    Bytes picture(places * 4);
    Hold(MakeColours(&file, RowOf(person.colour), 0, picture.data(), picture.size()), "the picture");
    Hold(Sum(picture) == then["picture"].text, "the bytes of the picture");
    Time("read a colour file",
         [&]
         {
             ColourFile again;
             Read(bytes.data(), bytes.size(), again, error);
         });
    Time(places > 1024 ? "colour picture, 256 x 256" : "colour picture, 32 x 32",
         [&] { MakeColours(&file, RowOf(person.colour), 0, picture.data(), picture.size()); });
}

void Compare(const Bytes& bytes, const json::Value& then, const Person&, MovementFile& file)
{
    Hold(Read(bytes.data(), bytes.size(), file, error), "reading");
    Hold(Sum(file.places) == then["points"].text, "points");
    const json::Value &differences = then["differences"], &positions = then["positions"];
    Hold(file.differences.size() == differences.list.size(), "how many differences");
    Hold(file.positions.size() == positions.list.size(), "how many positions");
    if (file.differences.size() != differences.list.size() || file.positions.size() != positions.list.size())
        return;
    Values steps;
    for (std::size_t i = 0; i < file.differences.size(); ++i)
    {
        Hold(file.differences[i].name == differences.list[i].text, "the name of a difference");
        for (std::size_t k = 0; k < std::size_t{file.points} * 3; ++k)
            steps.push_back(file.steps[i * file.points * 3 + k] * file.differences[i].scale);
    }
    Hold(Sum(steps) == then["moves"].text, "differences");
    for (std::size_t i = 0; i < file.positions.size(); ++i)
    {
        const Position& move = file.positions[i];
        const std::vector<json::Value>& which = positions.list[i]["which"].list;
        Hold(move.name == positions.list[i]["name"].text, "the name of a position");
        Hold(move.first == positions.list[i]["first"].number && move.count == which.size(), "its extra points");
        for (std::size_t k = 0; k < std::min<std::size_t>(move.count, which.size()); ++k)
            Hold(file.which[move.first - file.points + k] == which[k].number, "a point that moves");
    }
    Time("read a movement file",
         [&]
         {
             MovementFile again;
             Read(bytes.data(), bytes.size(), again, error);
         });
    // So many times that the clock can measure it.
    Values points(file.places.begin(), file.places.begin() + file.points * std::ptrdiff_t{3});
    if (!file.differences.empty())
        Time("1000 x one difference",
             [&]
             {
                 for (std::size_t i = 0; i < 1000; ++i)
                     AddDifference(file, i % file.differences.size(), 0.5f, points.data(), file.points);
             });
    if (!file.positions.empty())
        Time("1000 x one position",
             [&]
             {
                 for (std::size_t i = 0; i < 1000; ++i)
                     AddPosition(file, i % file.positions.size(), 0.5f, file.places.data(), file.places.size() / 3,
                                 points.data(), file.points);
             });
}

void Compare(const Sliders& sliders, const Traits& traits, const json::Value& names, const json::Value& values,
             const json::Value& general, Values person)
{
    Hold(sliders.names.size() == names.list.size(), "how many sliders");
    Values now;
    for (std::size_t i = 0; i < std::min(sliders.names.size(), names.list.size()); ++i)
    {
        Hold(sliders.names[i] == names.list[i].list[0].text, "the name of a slider");
        Hold(Sum(sliders.directions.data() + i * sliders.numbers, sliders.numbers * sizeof(float)) ==
                 names.list[i].list[1].text,
             "the direction of a slider");
        now.push_back(ValueOf(sliders, i, RowOf(person)));
    }
    double largest = 0;
    for (const float number : person)
        largest = std::max(largest, std::fabs(double{number}));
    Near("sliders", now, Numbers(values), largest);
    const auto both = [&] { return Values{ValueOf(traits.age, RowOf(person)), ValueOf(traits.gender, RowOf(person))}; };
    Near("age and man/woman", both(), Numbers(general["now"]), largest);
    SetTraits(traits, 40, 1, person.data(), person.size());
    Near("age and man/woman", both(), Numbers(general["then"]), largest);
    Near("numbers after setting age", person, Numbers(general["face"]), 40);
}

void Compare(const Bytes& bytes, const json::Value& then, const Person& person, ControlFile& file)
{
    Hold(Read(bytes.data(), bytes.size(), file, error), "reading");
    Hold(file.unevenSliders == then["shape_uneven"].list.size(), "how many uneven sliders");
    Compare(file.shape, file.shapeTraits, then["shape_even"], then["ask shape_even"], then["general shape_even"],
            person.even);
    Compare(file.colour, file.colourTraits, then["colour_even"], then["ask colour_even"], then["general colour_even"],
            person.colour);
    Time("read the control file",
         [&]
         {
             ControlFile again;
             Read(bytes.data(), bytes.size(), again, error);
         });
}

// ---- Damage ----

// Damages a file of the game many times and uses whatever can still be read. The checks for bounds and undefined
// behaviour, when the program is built with them, say what goes wrong.
template <class File> void Damage(const Bytes& whole, const Person& person, std::mt19937& chance)
{
    Values points;
    for (int i = 0; i < 40; ++i)
    {
        Bytes bytes = whole;
        for (int changes = 0; changes < 3; ++changes)
        {
            const std::size_t at = chance() % (chance() % 2 ? bytes.size() : 64);
            bytes[at] = static_cast<std::uint8_t>(chance());
        }
        if (chance() % 3 == 0)
            bytes.resize(chance() % bytes.size());
        File file;
        if (!Read(bytes.data(), bytes.size(), file, error))
            continue;
        if constexpr (std::is_same_v<File, ShapeFile>)
        {
            points.assign(std::size_t{std::min<std::uint32_t>(file.points, 100000)} * 3, 0);
            MoveToShape(&file, RowOf(person.even), RowOf(person.uneven), points.data(), points.size() / 3);
        }
        else if constexpr (std::is_same_v<File, ColourFile>)
        {
            Bytes picture(file.scales.empty() ? 0 : std::size_t{file.rows} * file.columns * 4);
            MakeColours(&file, RowOf(person.colour), 0, picture.data(), picture.size());
        }
        else if constexpr (std::is_same_v<File, MovementFile>)
        {
            points.assign(std::size_t{file.points} * 3, 0);
            for (std::size_t k = 0; k < file.differences.size(); ++k)
                AddDifference(file, k, 1, points.data(), file.points);
            for (std::size_t k = 0; k < file.positions.size(); ++k)
                AddPosition(file, k, 1, file.places.data(), file.places.size() / 3, points.data(), file.points);
        }
        else
        {
            Values even = person.even, colour = person.colour;
            SetSlider(file.shape, 0, 1, even.data(), even.size());
            SetTraits(file.shapeTraits, 40, 1, even.data(), even.size());
            SetTraits(file.colourTraits, 40, 1, colour.data(), colour.size());
        }
    }
}

template <class File>
void All(const std::filesystem::path& path, const json::Value& then, const Person& person, std::mt19937& chance)
{
    const Bytes bytes = Load(path);
    File file;
    error.clear();
    Compare(bytes, then, person, file);
    if (!error.empty())
        std::printf("%s\n", error.c_str());
    Damage<File>(bytes, person, chance);
}

std::string Lower(std::string text)
{
    std::replace(text.begin(), text.end(), '\\', '/');
    for (char& c : text)
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    return text;
}
} // namespace

int main(int argc, char** argv)
{
    if (argc != 3)
    {
        std::printf("faces_compare FOLDER GAME.JSON\n");
        return 2;
    }
    const Bytes text = Load(argv[2]);
    json::Value all;
    if (!json::Reader::Read(std::string(text.begin(), text.end()), all) || all.list.size() < 2)
    {
        std::printf("%s cannot be read\n", argv[2]);
        return 2;
    }
    if (Sum("abc", 3) != "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") // The example of FIPS.
    {
        std::printf("the sums of this tool are wrong\n");
        return 2;
    }
    const Values numbers = Numbers(all.list[0]["person"]);
    if (numbers.size() != 130)
    {
        std::printf("the person has %zu numbers\n", numbers.size());
        return 2;
    }
    const Person person{{numbers.begin(), numbers.begin() + 50},
                        {numbers.begin() + 50, numbers.begin() + 80},
                        {numbers.begin() + 80, numbers.end()}};

    std::vector<std::pair<std::string, std::filesystem::path>> files;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(argv[1]))
        if (entry.is_regular_file())
            files.emplace_back("/" + Lower(entry.path().generic_string()), entry.path());

    std::mt19937 chance(20261224);
    std::map<std::string, int> seen;
    for (std::size_t i = 1; i < all.list.size(); ++i)
    {
        const json::Value& then = all.list[i];
        current = Lower(then["file"].text);
        const std::string end = "/" + current;
        const auto found = std::find_if(files.begin(), files.end(),
                                        [&](const auto& f) {
                                            return f.first.size() >= end.size() &&
                                                   f.first.compare(f.first.size() - end.size(), end.size(), end) == 0;
                                        });
        Hold(found != files.end(), "the file is not there");
        if (found == files.end())
            continue;
        const std::string kind = current.substr(current.size() - 4);
        ++seen[kind];
        if (kind == ".egm")
            All<ShapeFile>(found->second, then, person, chance);
        else if (kind == ".egt")
            All<ColourFile>(found->second, then, person, chance);
        else if (kind == ".tri")
            All<MovementFile>(found->second, then, person, chance);
        else
            All<ControlFile>(found->second, then, person, chance);
    }
    for (const auto& [kind, count] : seen)
        std::printf("%s: %d files\n", kind.c_str(), count);
    std::printf("%d wrong\n\nLargest difference, as a part of what is allowed:\n", wrong);
    for (const auto& [what, most] : apart)
        std::printf("  %-28s %.4f\n", what.c_str(), most);
    std::printf("\nMilliseconds, the shortest of 15 tries:   files   middle  slowest   all\n");
    for (auto& [what, list] : times)
    {
        std::sort(list.begin(), list.end());
        double sum = 0;
        for (const double t : list)
            sum += t;
        std::printf("  %-38s %5zu %8.4f %8.4f %8.3f  %s\n", what.c_str(), list.size(), list[list.size() / 2],
                    list.back(), sum, slowest[what].c_str());
    }
    return wrong ? 1 : 0;
}
