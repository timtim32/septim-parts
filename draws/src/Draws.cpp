#include "septim/draws/Draws.h"

#include <cmath>
#include <cstring>
#include <new>

namespace septim::draws
{
namespace
{
// Puts small values one after another in 64 bits, and sees whether each is one that exists.
class Packer
{
public:
    void Bits(std::uint32_t value, std::uint32_t bits)
    {
        packed = packed << bits | value;
    }
    // `last` is the highest value of the enum.
    template <typename Enum> void Add(Enum value, Enum last, std::uint32_t bits)
    {
        good = good && value <= last;
        Bits(static_cast<std::uint32_t>(value), bits);
    }
    void Add(Compare c) { Add(c, Compare::Always, 3); }
    void Add(Mark m) { Add(m, Mark::OneLessRound, 3); }
    void Add(const Mix& m)
    {
        Add(m.forNew, Factor::OneMinusThereAlpha, 4);
        Add(m.forThere, Factor::OneMinusThereAlpha, 4);
        Add(m.join, Join::Largest, 3);
    }

    std::uint64_t packed = 0;
    bool good = true;
};

bool ChangesNothing(const Mix& m)
{
    return m.forNew == Factor::One && m.forThere == Factor::Zero && m.join == Join::Add;
}

// What does the same becomes the same.
Settings Plain(Settings s)
{
    const Settings first;
    // How a channel mixes that is not written.
    if ((s.channels & COLOUR) == 0)
        s.colour = first.colour;
    if ((s.channels & ALPHA) == 0)
        s.alpha = first.alpha;
    if (!s.mixes || (ChangesNothing(s.colour) && ChangesNothing(s.alpha)))
    {
        s.mixes = false;
        s.colour = first.colour;
        s.alpha = first.alpha;
    }
    if (!s.testsDepth || (s.depth == Compare::Always && !s.writesDepth))
    {
        s.testsDepth = s.writesDepth = false;
        s.depth = first.depth;
    }
    if (!s.testsDepth)
        s.movesDepth = s.movesBySlope = 0;
    s.movesDepth += 0.0f; // -0 is 0.
    s.movesBySlope += 0.0f;
    if (s.mirrored && s.drawn != Sides::Both)
        s.drawn = s.drawn == Sides::Front ? Sides::Back : Sides::Front;
    s.mirrored = false;
    if (!s.cutsOut || s.alphaStays == Compare::Always)
    {
        s.cutsOut = false;
        s.alphaStays = first.alphaStays;
    }
    if (!s.stencil.on)
        s.stencil = first.stencil;
    return s;
}

std::uint64_t BitsOf(float v)
{
    std::uint32_t bits;
    std::memcpy(&bits, &v, sizeof(bits));
    return bits;
}

bool Fail(std::string& error, const std::string& text)
{
    error = text;
    return false;
}

bool Same(const Rectangle& a, const Rectangle& b)
{
    return a.left == b.left && a.top == b.top && a.wide == b.wide && a.high == b.high;
}
} // namespace

View ViewOf(const Rectangle& window) noexcept
{
    return {static_cast<float>(window.left) + 0.5f, static_cast<float>(window.top) + 0.5f,
            static_cast<float>(window.wide), static_cast<float>(window.high)};
}

std::size_t Draws::Mixed::operator()(const Key& key) const noexcept
{
    std::uint64_t h = (key.a ^ ((key.b ^ (key.c * 0x94D049BB133111EBU)) * 0x9E3779B97F4A7C15U)) * 0xBF58476D1CE4E5B9U;
    h ^= h >> 32;
    return static_cast<std::size_t>(h);
}

std::uint32_t Draws::NumberOf(const Settings& plain, const Key& key)
{
    if (lastSettings.number != NONE && lastSettings.key == key)
        return lastSettings.number;
    const auto found = settingNumbers.find(key);
    std::uint32_t number = static_cast<std::uint32_t>(settings.size());
    if (found != settingNumbers.end())
        number = found->second;
    else
    {
        settings.reserve(settings.size() + 1); // So that both get it, or neither.
        settingNumbers.emplace(key, number);
        settings.push_back(plain);
    }
    lastSettings = {key, number};
    return number;
}

std::uint32_t Draws::NumberOf(const Reading& plain, const Key& key, std::uint32_t place)
{
    Last& last = lastReadings[place];
    if (last.number != NONE && last.key == key)
        return last.number;
    const auto found = readingNumbers.find(key);
    std::uint32_t number = static_cast<std::uint32_t>(readings.size());
    if (found != readingNumbers.end())
        number = found->second;
    else
    {
        readings.reserve(readings.size() + 1);
        readingNumbers.emplace(key, number);
        readings.push_back(plain);
    }
    last = {key, number};
    return number;
}

bool Draws::Begin(const Pass& next) noexcept
{
    const bool clears =
        next.colour == Before::Clear || next.depth == Before::Clear || next.stencil == Before::Clear;
    if (begun && !clears && next.picture == pass.picture && next.depthPicture == pass.depthPicture &&
        Same(next.window, pass.window))
        return false;
    pass = next;
    begun = true;
    Forget();
    return true;
}

bool Draws::Add(const Order& order, Told& told, std::string& error) noexcept
try
{
    if (!begun)
        return Fail(error, "a draw before the first pass");
    if (order.vertexShader == NONE)
        return Fail(error, "a draw without a vertex shader");

    // The settings.
    const Settings plain = Plain(order.settings);
    Packer mixing, rest;
    mixing.Bits(plain.mixes, 1);
    mixing.Add(plain.colour);
    mixing.Add(plain.alpha);
    rest.Bits(plain.testsDepth, 1);
    rest.Add(plain.depth);
    rest.Bits(plain.writesDepth, 1);
    rest.Add(plain.drawn, Sides::Both, 2);
    rest.Bits(plain.cutsOut, 1);
    rest.Add(plain.alphaStays);
    rest.Add(plain.channels, static_cast<std::uint8_t>(ALL), 4);
    rest.Bits(plain.cutByPlane, 1);
    rest.Bits(plain.stencil.on, 1);
    rest.Add(plain.stencil.compare);
    rest.Bits(plain.stencil.number, 8);
    rest.Bits(plain.stencil.reads, 8);
    rest.Bits(plain.stencil.writes, 8);
    rest.Add(plain.stencil.fails);
    rest.Add(plain.stencil.passes);
    rest.Add(plain.stencil.behind);
    if (!mixing.good || !rest.good)
        return Fail(error, "a setting with a value that does not exist");
    if (!std::isfinite(plain.movesDepth) || !std::isfinite(plain.movesBySlope))
        return Fail(error, "depth is moved by what is no number");
    if (plain.cutsOut && order.cutOff > 255)
        return Fail(error, "a cut-off of " + std::to_string(order.cutOff) + ", and 255 is the highest");

    // The pictures. First all are looked at, so that a wrong order leaves nothing behind.
    if (order.pictures == nullptr && order.pictureCount > 0)
        return Fail(error, "a number of pictures without the pictures");
    std::uint32_t seen = 0;
    Reading ways[PLACES];
    Key keys[PLACES];
    for (std::uint32_t i = 0; i < order.pictureCount; ++i)
    {
        const Picture& p = order.pictures[i];
        if (p.place >= PLACES)
            return Fail(error, "a picture at place " + std::to_string(p.place) + ", and 15 is the highest");
        const std::uint32_t bit = 1U << p.place;
        if ((order.reads & bit) == 0 || p.picture == NONE)
            continue;
        const auto at = [&] { return " at place " + std::to_string(p.place); };
        if ((seen & bit) != 0)
            return Fail(error, "two pictures" + at());
        seen |= bit;
        if (p.picture == pass.picture || (p.picture == pass.depthPicture && (plain.writesDepth || plain.stencil.on)))
            return Fail(error, "the picture" + at() + " is drawn into by the same draw");

        Reading& way = ways[p.place];
        way = p.reading;
        if (p.sizes <= 1)
            way.between = Filter::Off;
        if (way.shift == 0 || (way.between == Filter::Off && way.larger == way.smaller))
            way.shift = 0; // Also for -0.
        Packer packer;
        packer.Add(way.across, Reach::Edge, 1);
        packer.Add(way.down, Reach::Edge, 1);
        packer.Add(way.deep, Reach::Edge, 1);
        packer.Add(way.larger, Filter::Linear, 2);
        packer.Add(way.smaller, Filter::Linear, 2);
        packer.Add(way.between, Filter::Linear, 2);
        if (!packer.good || way.larger == Filter::Off || way.smaller == Filter::Off || !std::isfinite(way.shift))
            return Fail(error, "the picture" + at() + " is read in a way that does not exist");
        keys[p.place] = {packer.packed, BitsOf(way.shift), 0};
    }
    const std::uint32_t missing = order.reads & ~seen;
    for (std::uint32_t place = 0; missing != 0 && place < PLACES; ++place)
        if ((missing >> place & 1) != 0)
            return Fail(error, "no picture at place " + std::to_string(place) + ", where the shader reads one");

    told.settings = NumberOf(plain, {mixing.packed, rest.packed, BitsOf(plain.movesDepth) << 32 | BitsOf(plain.movesBySlope)});
    for (std::uint32_t i = 0; i < order.pictureCount; ++i)
    {
        const Picture& p = order.pictures[i];
        if ((seen >> p.place & 1) == 0 || p.picture == NONE)
            continue;
        told.pictures[p.place] = p.picture;
        told.readings[p.place] = NumberOf(ways[p.place], keys[p.place], p.place);
    }

    // What the card does not have yet. From here on nothing fails.
    const auto lacks = [&](Part part, bool same) { return (card.parts & part) == 0 || !same ? part : 0; };
    std::uint32_t anew = lacks(SHADERS, card.vertexShader == order.vertexShader && card.pixelShader == order.pixelShader);
    anew |= lacks(SETTINGS, card.settings == told.settings);
    anew |= lacks(MESH, card.mesh == order.mesh.mesh);
    anew |= lacks(CUT, card.cuts == order.cuts && (!order.cuts || Same(card.cut, order.cut)));
    if (plain.cutsOut)
    {
        anew |= lacks(CUT_OFF, card.cutOff == order.cutOff);
        card.cutOff = order.cutOff;
    }
    std::uint32_t newPictures = 0;
    for (std::uint32_t place = 0; seen >> place != 0; ++place)
    {
        if ((seen >> place & 1) == 0)
            continue;
        const std::uint32_t picture = told.pictures[place], reading = told.readings[place];
        if ((card.places >> place & 1) == 0 || card.pictures[place] != picture || card.readings[place] != reading)
            newPictures |= 1U << place;
        card.pictures[place] = picture;
        card.readings[place] = reading;
    }
    card.places = static_cast<std::uint16_t>(card.places | seen);
    card.parts = static_cast<std::uint8_t>(card.parts | anew);
    card.vertexShader = order.vertexShader;
    card.pixelShader = order.pixelShader;
    card.settings = told.settings;
    card.mesh = order.mesh.mesh;
    card.cuts = order.cuts;
    card.cut = order.cut;
    told.anew = static_cast<std::uint8_t>(anew);
    told.newPictures = static_cast<std::uint16_t>(newPictures);
    return true;
}
catch (const std::bad_alloc&)
{
    error.clear();
    return false;
}
} // namespace septim::draws
