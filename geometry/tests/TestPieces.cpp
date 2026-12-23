#include "Check.h"

#include "septim/geometry/Pieces.h"

#include <algorithm>
#include <cstdio>
#include <deque>
#include <vector>

using namespace septim::geometry;

namespace
{
struct Dice
{
    std::uint64_t state;
    std::uint32_t Roll(std::uint32_t sides)
    {
        state = state * 6364136223846793005u + 1442695040888963407u;
        return static_cast<std::uint32_t>(state >> 33) % sides;
    }
};
} // namespace

TEST_CASE("pieces: handed out, given back, and free when the card is done")
{
    Pieces pieces(100);
    CHECK(!pieces.Take(0, 1));
    CHECK(!pieces.Take(0x80000000u, 1));
    CHECK_EQ(pieces.Buffers(), 0u);
    const auto a = pieces.Take(60, 1), b = pieces.Take(40, 2);
    REQUIRE(a && b);
    CHECK_EQ(pieces.Buffers(), 1u);
    CHECK_EQ(pieces.UsedOf(0), 100u);
    CHECK(pieces.GiveBack(*a, 7));
    CHECK(!pieces.GiveBack(*a, 7)); // Not twice.
    Piece other = *b;
    other.first += 1;
    CHECK(!pieces.GiveBack(other, 7));
    other.id = 1000;
    CHECK(!pieces.GiveBack(other, 7));

    // The card may still use it.
    pieces.Done(6);
    const auto c = pieces.Take(60, 3);
    REQUIRE(c.has_value());
    CHECK_EQ(c->buffer, 1u);
    pieces.Done(7);
    const auto d = pieces.Take(60, 4);
    REQUIRE(d.has_value());
    CHECK(d->buffer == 0 && d->first == 0);

    // More than fits in one: a buffer of its own.
    const auto large = pieces.Take(1000, 5);
    REQUIRE(large.has_value());
    CHECK_EQ(large->buffer, 2u);
    CHECK_EQ(pieces.SizeOf(2), 1000u);

    std::vector<std::uint64_t> owners;
    pieces.ForEach(0, [&](const Piece& p, std::uint64_t owner) { owners.push_back(owner * 1000 + p.first); });
    CHECK(owners == (std::vector<std::uint64_t>{4000, 2060}));

    CHECK(!pieces.Drop(2));
    CHECK(pieces.GiveBack(*large, 8));
    CHECK(!pieces.Drop(2));
    pieces.Done(8);
    CHECK(pieces.Drop(2));
    CHECK(!pieces.Drop(2));
    CHECK(!pieces.Drop(3));
    CHECK_EQ(pieces.SizeOf(2), 0u);
    const auto again = pieces.Take(500, 6);
    REQUIRE(again.has_value());
    CHECK_EQ(again->buffer, 2u);
    CHECK_EQ(pieces.SizeOf(2), 500u);
}

TEST_CASE("pieces: a million times at random")
{
    // Sizes as in a game: mostly small, sometimes large. A buffer holds some thousand meshes.
    constexpr std::uint32_t ROOM = 1 << 20;
    Pieces pieces(ROOM);
    Dice dice{5};
    struct Held
    {
        Piece piece;
        std::uint64_t owner;
    };
    std::vector<Held> held;
    std::deque<std::pair<std::uint64_t, Held>> waiting;
    std::vector<std::vector<std::uint8_t>> busy; // Which rows are taken, by our own count.
    std::uint64_t moment = 0, owner = 0, sum = 0;
    bool right = true;
    const std::uint64_t target = 6 * std::uint64_t{ROOM};
    double worst = 0;
    const auto mark = [&](const Piece& p, std::uint8_t from, std::uint8_t to)
    {
        for (std::uint32_t i = p.first; i < p.first + p.count; ++i)
        {
            right = right && busy[p.buffer][i] == from;
            busy[p.buffer][i] = to;
        }
    };
    for (int turn = 0; turn < 1000000; ++turn)
    {
        const bool take = held.empty() || (sum < target ? dice.Roll(100) < 55 : dice.Roll(100) < 45);
        if (take)
        {
            const std::uint32_t scale = dice.Roll(12);
            const std::uint32_t count = 3 + dice.Roll(16u << scale);
            const auto piece = pieces.Take(count, ++owner);
            REQUIRE(piece.has_value());
            if (pieces.Buffers() > busy.size())
            {
                busy.resize(pieces.Buffers());
                busy.back().resize(pieces.SizeOf(piece->buffer));
                // A new buffer was needed. How much was free, but in holes too small?
                std::uint64_t room = 0, used = 0;
                for (std::uint32_t b = 0; b + 1 < pieces.Buffers(); ++b)
                {
                    room += pieces.SizeOf(b);
                    used += pieces.UsedOf(b);
                }
                if (room != 0)
                    worst = std::max(worst, 1.0 - static_cast<double>(used) / static_cast<double>(room));
            }
            if (piece->count != count || piece->first + count > pieces.SizeOf(piece->buffer))
                right = false;
            else
                mark(*piece, 0, 1);
            sum += count;
            held.push_back({*piece, owner});
        }
        else
        {
            const std::uint32_t which = dice.Roll(static_cast<std::uint32_t>(held.size()));
            right = right && pieces.GiveBack(held[which].piece, moment);
            sum -= held[which].piece.count;
            waiting.push_back({moment, held[which]});
            held[which] = held.back();
            held.pop_back();
        }
        if (turn % 50 == 0)
        {
            // The card is two frames behind.
            ++moment;
            if (moment >= 2)
                pieces.Done(moment - 2);
            while (!waiting.empty() && waiting.front().first + 2 <= moment)
            {
                mark(waiting.front().second.piece, 1, 0);
                waiting.pop_front();
            }
        }
    }
    CHECK(right);
    std::printf("  %u buffers, at most %.1f%% lost in holes\n", pieces.Buffers(), worst * 100);
    CHECK(worst < 0.25);

    // What it says about each buffer is what we hold.
    std::vector<std::uint64_t> told, ours;
    std::uint64_t used = 0, busyRows = 0;
    for (std::uint32_t b = 0; b < pieces.Buffers(); ++b)
    {
        pieces.ForEach(b, [&](const Piece&, std::uint64_t o) { told.push_back(o); });
        used += pieces.UsedOf(b);
        busyRows += static_cast<std::uint64_t>(std::count(busy[b].begin(), busy[b].end(), 1));
    }
    for (const Held& h : held)
        ours.push_back(h.owner);
    std::sort(told.begin(), told.end());
    std::sort(ours.begin(), ours.end());
    CHECK(told == ours);
    CHECK_EQ(used, busyRows);

    // All back: every buffer is one free piece again.
    for (const Held& h : held)
        CHECK(pieces.GiveBack(h.piece, moment));
    pieces.Done(moment);
    for (std::uint32_t b = 0; b < pieces.Buffers(); ++b)
        CHECK(pieces.Drop(b));
}
