#include "septim/picture-store/Store.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <new>

namespace septim
{
namespace picture_store
{
namespace
{
constexpr std::uint64_t NEVER = ~std::uint64_t{0};
constexpr std::uint64_t UNUSED_FRAMES = 600; // A picture from a file that was not drawn with for so long goes first.
constexpr std::uint32_t SMALLEST_SIDE = 32;  // A picture from a file is not made smaller than this.
constexpr std::uint32_t SKIP_AT_FIRST = 2;   // So many sizes a new picture does without before others must give way.
constexpr std::size_t BACK_PER_FRAME = 4;    // Pictures that get their largest sizes back.
constexpr std::uint32_t LARGEST_SIDE = 65536;
constexpr std::uint32_t SLOT_BITS = 20;
constexpr std::uint32_t SLOTS = (1u << SLOT_BITS) - 1;

Shape Without(Shape shape, std::uint32_t skipped)
{
    shape.width = std::max(1u, shape.width >> skipped);
    shape.height = std::max(1u, shape.height >> skipped);
    shape.sizes -= skipped;
    return shape;
}

bool Same(const Shape& a, const Shape& b)
{
    return a.width == b.width && a.height == b.height && a.kind.name == b.kind.name && a.sizes == b.sizes &&
           a.sides == b.sides;
}

// Makes sure that `more` can be added without asking for memory.
template <class T> void Ready(std::vector<T>& list, std::size_t more)
{
    if (list.capacity() - list.size() < more)
        list.reserve(std::max(list.size() + more, 2 * list.capacity()));
}
} // namespace

std::uint64_t BytesOf(const Shape& s) noexcept
{
    if (s.width == 0 || s.height == 0 || s.width > LARGEST_SIDE || s.height > LARGEST_SIDE || s.kind.bytes == 0 ||
        s.sizes == 0 || s.sides == 0 || s.sides > 2048 ||
        (std::max(s.width, s.height) >> (s.sizes - 1 > 31 ? 31 : s.sizes - 1)) == 0)
        return 0;
    std::uint64_t points = 0;
    for (std::uint32_t i = 0; i < s.sizes; ++i)
    {
        const std::uint64_t w = std::max(1u, s.width >> i), h = std::max(1u, s.height >> i);
        points += s.kind.blocks ? (w + 3) / 4 * ((h + 3) / 4) : w * h;
    }
    return points * s.kind.bytes * s.sides;
}

const char* TextOf(Fault fault) noexcept
{
    switch (fault)
    {
    case Fault::None:
        return "good";
    case Fault::NoRoom:
        return "no room on the card: the picture is 1 x 1 for now";
    case Fault::NoMemory:
        return "no memory for the book of pictures";
    case Fault::NoSuchPicture:
        return "there is no such picture";
    case Fault::BadShape:
        return "there can be no picture of this shape";
    case Fault::BadFrame:
        return "a frame with a number that is not higher than the last";
    case Fault::NotOpen:
        return "a picture is closed that is not open";
    case Fault::NotATarget:
        return "a picture is drawn into that is no target";
    case Fault::NotBorrowed:
        return "a target is used that nobody has borrowed";
    case Fault::ReadsItsTarget:
        return "a pass reads what it draws into";
    case Fault::DepthTooSmall:
        return "a depth picture is smaller than what is drawn with it";
    case Fault::NotOnCard:
        return "a picture is read back that is not on the card; its points are in its file";
    case Fault::ReadBackAgain:
        return "a picture is read back in every frame, and that stops everything";
    }
    return "";
}

struct Store::Book
{
    enum class Role : std::uint8_t
    {
        File,
        Game,
        Target
    };

    // One slot. Its image is what stands for it on the card now.
    struct Picture
    {
        Shape shape{};
        std::uint64_t fullBytes = 0, imageBytes = 0;
        std::uint64_t moment = 0;      // When the card last had to do with the image.
        std::uint64_t drawnIn = NEVER; // The last frame that drew with it.
        std::uint64_t seenIn = 0;      // The same, or the frame in which it was made.
        std::uint64_t triedIn = NEVER; // The last frame in which there was no room for it.
        std::uint64_t idleSince = 0;   // Targets: the frame in which it was given back.
        std::uint64_t batch = 0;       // With which Take the last thing to do with the image goes out.
        std::uint32_t image = 0;       // 0: not on the card.
        std::uint32_t skipped = 0, open = 0;
        std::uint32_t turn = 0; // How often the slot was used; part of the number.
        Role role = Role::File;
        bool there = false, standIn = false, borrowed = false, stays = false;
    };
    // An image that nobody needs any more.
    struct Old
    {
        std::uint64_t moment, bytes, drawnIn, batch;
        std::uint32_t image;
        Id picture;
        bool operator<(const Old& o) const { return moment != o.moment ? moment > o.moment : image > o.image; }
    };
    struct Ended
    {
        std::uint64_t frame, moment;
    };
    struct Candidate
    {
        std::uint64_t order;
        std::uint32_t slot, image;
        bool operator<(const Candidate& o) const { return order != o.order ? order < o.order : image < o.image; }
    };

    mutable std::mutex lock;
    std::atomic<bool> anything{false};
    std::uint64_t room = 0, frame = 0, readBackIn = NEVER;
    std::uint32_t window[2] = {1, 1};

    // The time of the card. A frame has one moment, and one more for each Wait halfway through it.
    std::uint64_t now = 1, done = 0;
    std::vector<Ended> ended; // Frames that the card may still be busy with.

    std::vector<Picture> pictures;
    std::vector<std::uint32_t> freeSlots, idle;
    std::vector<Old> olds; // A heap, the earliest moment on top.
    std::vector<Thing> things;
    std::uint64_t batch = 1; // One more with each Take.
    std::uint32_t images = 0;
    std::uint64_t cardBytes = 0, waitingBytes = 0, wantedBytes = 0, refused = 0, waits = 0;
    bool lesser = false; // Perhaps some picture is smaller than it should be.

    // Who gives way, put in order once per frame: 0 by age, 1 by size.
    std::vector<Candidate> candidates[2];
    std::size_t next[2] = {};
    std::uint64_t orderedIn[2] = {NEVER, NEVER};

    // ---- Numbers ----

    Id IdOf(std::uint32_t slot) const { return (slot + 1) | pictures[slot].turn << SLOT_BITS; }

    Picture* Find(Id id)
    {
        const std::uint32_t slot = (id & SLOTS) - 1;
        if (slot >= pictures.size())
            return nullptr;
        Picture& p = pictures[slot];
        return p.there && p.turn == id >> SLOT_BITS ? &p : nullptr;
    }
    std::uint32_t SlotOf(const Picture& p) const { return static_cast<std::uint32_t>(&p - pictures.data()); }

    // Everything that an order can add is made room for here, so that it cannot stop halfway. An order at most
    // shrinks each picture twice and then throws it away.
    void Prepare()
    {
        const std::size_t n = pictures.size() + 1;
        Ready(things, 7 * n + olds.size() + ended.size() + 8);
        Ready(olds, 3 * n);
        Ready(ended, 2);
        Ready(idle, n);
        Ready(freeSlots, n);
        for (std::vector<Candidate>& c : candidates)
            if (c.capacity() < n)
                c.reserve(2 * n);
    }

    // ---- Room ----

    std::uint64_t Limit() const { return room - room / 1024; }
    bool Fits(std::uint64_t bytes) const { return bytes <= Limit() && cardBytes <= Limit() - bytes; }
    bool DrawnNow(const Picture& p) const { return p.drawnIn == frame; }

    Thing& Add(Do what, Id picture, std::uint32_t image)
    {
        things.push_back(Thing{what, From::Game, false, false, picture, image, 0, 0, Shape{}, 0});
        return things.back();
    }

    void Gone(const Old& old)
    {
        Add(Do::ThrowAway, old.picture, old.image);
        cardBytes -= old.bytes;
    }

    void Release()
    {
        while (!olds.empty() && olds.front().moment <= done)
        {
            std::pop_heap(olds.begin(), olds.end());
            const Old old = olds.back();
            olds.pop_back();
            waitingBytes -= old.bytes;
            Gone(old);
        }
    }

    // Has the card finish all frames before this one: a stop for one of them can give back what waits for any. So there
    // is at most one in a frame.
    void WaitForPast()
    {
        ++waits;
        Add(Do::Wait, NO_PICTURE, 0).frame = ended.back().frame;
        done = ended.back().moment;
        ended.clear();
        Release();
    }
    // The same with all of this frame that has been handed out until now.
    void WaitForAll()
    {
        ++waits;
        Add(Do::Wait, NO_PICTURE, 0).frame = frame;
        done = now++;
        ended.clear();
        // What this frame drew with stays until its end: the draw itself may still have to come.
        for (Old& old : olds)
            if (old.drawnIn == frame)
                old.moment = now;
        for (Picture& p : pictures)
            if (DrawnNow(p))
                p.moment = now;
        std::make_heap(olds.begin(), olds.end());
        Release();
    }

    // What nobody has taken yet when a frame begins is done on the card in the new one. So its images are busy in that,
    // and a wait halfway through the last frame becomes one halfway through this one.
    void Late(std::uint64_t last)
    {
        for (Thing& t : things)
        {
            if (t.what == Do::Wait && t.frame == last)
                t.frame = frame;
            Picture* p = Find(t.picture);
            if (p && p->image == t.image && p->batch == batch)
                p->moment = now;
        }
        bool moved = false;
        for (Old& old : olds)
            if (old.batch == batch)
            {
                old.moment = now;
                moved = true;
            }
        if (moved)
            std::make_heap(olds.begin(), olds.end());
    }

    // Takes the image of a picture off the card, now or when the card is done with it.
    void TakeOff(Picture& p)
    {
        if (p.image == 0)
            return;
        const Old old{p.moment, p.imageBytes, p.drawnIn, p.batch, p.image, IdOf(SlotOf(p))};
        if (p.moment <= done)
            Gone(old);
        else
        {
            olds.push_back(old);
            std::push_heap(olds.begin(), olds.end());
            waitingBytes += old.bytes;
        }
        p.image = 0;
        p.imageBytes = 0;
        p.skipped = 0;
        p.standIn = false;
    }

    // The same, but the room must be there at once. False when that cannot be.
    bool TakeOffNow(Picture& p, bool stopHere)
    {
        if (p.moment == now && !stopHere)
            return false;
        if (p.moment == now)
            WaitForAll();
        else if (p.moment > done)
            WaitForPast();
        TakeOff(p);
        return true;
    }

    void PutOn(Picture& p, std::uint32_t skipped, bool standIn)
    {
        const Shape shape = standIn ? Shape{1, 1, p.shape.kind, 1, p.shape.sides} : Without(p.shape, skipped);
        p.image = ++images;
        p.imageBytes = BytesOf(shape);
        p.moment = now;
        p.batch = batch;
        p.skipped = skipped;
        p.standIn = standIn;
        cardBytes += p.imageBytes;
        Thing& t = Add(Do::Make, IdOf(SlotOf(p)), p.image);
        t.from = p.role == Role::File ? From::File : From::Game;
        t.target = p.role == Role::Target;
        t.standIn = standIn;
        t.skipped = skipped;
        t.shape = shape;
        lesser |= standIn || skipped > 0;
    }

    static bool CanSkip(const Picture& p, std::uint32_t skipped)
    {
        return skipped < p.shape.sizes && std::max(p.shape.width, p.shape.height) >> skipped >= SMALLEST_SIDE;
    }
    static std::uint64_t BytesWithout(const Picture& p, std::uint32_t skipped)
    {
        return skipped == 0 ? p.fullBytes : BytesOf(Without(p.shape, skipped));
    }

    // ---- Giving way ----

    // The next picture from a file that may give way, or none. Pictures of this frame are in it only after Again.
    Picture* Next(int list)
    {
        if (orderedIn[list] != frame)
        {
            orderedIn[list] = frame;
            next[list] = 0;
            candidates[list].clear();
            for (std::uint32_t i = 0; i < pictures.size(); ++i)
            {
                const Picture& p = pictures[i];
                if (p.there && p.role == Role::File && p.image != 0 && !p.standIn && !DrawnNow(p) &&
                    (list == 1 || frame - p.seenIn >= UNUSED_FRAMES))
                    candidates[list].push_back({list == 0 ? p.seenIn : ~p.imageBytes, i, p.image});
            }
            std::sort(candidates[list].begin(), candidates[list].end());
        }
        while (next[list] < candidates[list].size())
        {
            const Candidate c = candidates[list][next[list]++];
            Picture& p = pictures[c.slot];
            if (p.there && p.image == c.image && !DrawnNow(p))
                return &p;
        }
        return nullptr;
    }
    void Again(int list) { orderedIn[list] = NEVER; }

    void Forget(std::size_t idleAt)
    {
        Picture& p = pictures[idle[idleAt]];
        idle.erase(idle.begin() + static_cast<std::ptrdiff_t>(idleAt));
        Remove(p);
    }

    // Free targets, until the bytes fit; and with those that the card may still use, until they would after a wait.
    void ForgetTargets(std::uint64_t bytes, bool alsoBusy)
    {
        for (std::size_t i = 0; i < idle.size() && !Fits(bytes);)
        {
            if (alsoBusy && cardBytes - waitingBytes + bytes <= Limit())
                return;
            const Picture& p = pictures[idle[i]];
            if (DrawnNow(p) || (p.moment > done && !alsoBusy))
                ++i;
            else
                Forget(i);
        }
    }

    // The first three steps: free targets, files that were not drawn with for long, and what waits for the card. A wait
    // stops the whole game, and can be seen; reading a file again seldom can. So no file goes that need not, and none
    // for which the card must be waited for.
    void MakeRoom(std::uint64_t bytes)
    {
        ForgetTargets(bytes, false);
        while (!Fits(bytes))
        {
            Picture* p = Next(0);
            if (!p)
                break;
            if (p->moment <= done)
                TakeOff(*p);
        }
        ForgetTargets(bytes, true);
        if (!Fits(bytes) && !olds.empty() && olds.front().moment < now)
            WaitForPast();
    }

    // Stops halfway through a frame, when that gives anything back.
    void Stop()
    {
        if (std::any_of(olds.begin(), olds.end(), [&](const Old& o) { return o.drawnIn != frame; }))
            WaitForAll();
    }

    // The last step: the largest pictures from files do with one size less.
    void Shrink(std::uint64_t bytes, bool stopHere)
    {
        while (!Fits(bytes))
        {
            Picture* p = Next(1);
            if (!p)
                return;
            const std::uint32_t skipped = p->skipped + 1;
            if (CanSkip(*p, skipped) && TakeOffNow(*p, stopHere))
                PutOn(*p, skipped, false);
        }
    }

    // For what the game cannot do without: every picture from a file that this frame has not drawn with goes, if need
    // be.
    void Clear(std::uint64_t bytes)
    {
        Again(1);
        while (!Fits(bytes))
        {
            Picture* p = Next(1);
            if (!p)
                break;
            TakeOffNow(*p, true);
        }
        Again(1);
    }

    // An image of 1 x 1, for which a piece of the room is kept back. When a frame has used up even that, the card must
    // first let go of what was dropped in it.
    void StandIn(Picture& p)
    {
        const std::uint64_t bytes = std::uint64_t{p.shape.kind.bytes} * p.shape.sides;
        if (cardBytes + bytes > room)
            Stop();
        PutOn(p, 0, true);
    }

    // Gives a picture an image as good as there is room for. It may have one of 1 x 1. False: no room.
    bool Place(Picture& p)
    {
        std::uint32_t skipped = 0;
        if (p.role != Role::File)
        {
            // With nothing in the way of it there is no reason to look.
            if (!Fits(p.fullBytes) && p.fullBytes <= Limit())
            {
                MakeRoom(p.fullBytes);
                Shrink(p.fullBytes, false);
                if (!Fits(p.fullBytes))
                    Stop();
                Again(1); // Also what this frame has brought.
                Shrink(p.fullBytes, true);
                if (!Fits(p.fullBytes))
                    Clear(p.fullBytes);
            }
        }
        else if (!Fits(p.fullBytes))
        {
            MakeRoom(p.fullBytes);
            while (skipped < SKIP_AT_FIRST && !Fits(BytesWithout(p, skipped)) && CanSkip(p, skipped + 1))
                ++skipped;
            Shrink(BytesWithout(p, skipped), false);
        }
        if (!Fits(BytesWithout(p, skipped)))
        {
            p.triedIn = frame;
            return false;
        }
        TakeOff(p);
        PutOn(p, skipped, false);
        return true;
    }

    // Lets pictures have their full size again when there is plenty of room.
    void GiveMore()
    {
        const std::uint64_t spare = room / 16;
        if (!lesser || !Fits(spare))
            return;
        lesser = false;
        std::vector<Candidate>& list = candidates[1];
        list.clear();
        Again(1);
        for (std::uint32_t i = 0; i < pictures.size(); ++i)
        {
            const Picture& p = pictures[i];
            if (!p.there || p.image == 0 || (!p.standIn && p.skipped == 0) || p.role == Role::Game)
                continue;
            lesser = true;
            list.push_back(
                {p.role == Role::Target ? 0 : ~p.seenIn, i, p.image}); // What was drawn with last goes first.
        }
        std::sort(list.begin(), list.end());
        std::size_t given = 0;
        for (const Candidate& c : list)
        {
            Picture& p = pictures[c.slot];
            std::uint32_t skipped = 0;
            while (!Fits(BytesWithout(p, skipped) + spare) && CanSkip(p, skipped + 1) &&
                   (p.standIn || skipped + 1 < p.skipped))
                ++skipped;
            if (!Fits(BytesWithout(p, skipped) + spare))
                continue;
            TakeOff(p);
            PutOn(p, skipped, false);
            if (++given == BACK_PER_FRAME)
                break;
        }
    }

    // ---- Coming and going ----

    Given New(const Shape& shape, Role role, bool stays)
    {
        const std::uint64_t bytes = BytesOf(shape);
        if (bytes == 0)
            return {NO_PICTURE, Fault::BadShape};
        std::uint32_t slot;
        if (!freeSlots.empty())
        {
            slot = freeSlots.back();
            freeSlots.pop_back();
        }
        else
        {
            if (pictures.size() == SLOTS)
                return {NO_PICTURE, Fault::NoMemory};
            slot = static_cast<std::uint32_t>(pictures.size());
            pictures.emplace_back();
        }
        Picture& p = pictures[slot];
        const std::uint32_t turn = p.turn;
        p = Picture();
        p.turn = turn;
        p.shape = shape;
        p.fullBytes = bytes;
        p.seenIn = frame;
        p.role = role;
        p.stays = stays;
        p.there = true;
        p.borrowed = role == Role::Target;
        wantedBytes += bytes;
        const bool placed = Place(p);
        if (!placed)
        {
            StandIn(p);
            refused += role != Role::File;
        }
        return {IdOf(slot), placed ? Fault::None : Fault::NoRoom};
    }

    void Remove(Picture& p)
    {
        TakeOff(p);
        wantedBytes -= p.fullBytes;
        p.there = false;
        p.turn = (p.turn + 1) & (~0u >> SLOT_BITS);
        freeSlots.push_back(SlotOf(p));
    }

    void Draw(Picture& p)
    {
        p.drawnIn = p.seenIn = frame;
        p.moment = now;
    }
    // After Draw, for a picture from a file: it may have to come back.
    void Fetch(Picture& p)
    {
        if (p.role != Role::File || (p.image != 0 && !p.standIn) || p.triedIn == frame)
            return;
        if (!Place(p) && p.image == 0)
            StandIn(p);
    }

    // Runs an order with the book locked. An order that could not be prepared for lack of memory gives `without`.
    template <class R, class F> R Order(R without, F f) noexcept
    {
        const std::lock_guard<std::mutex> locked(lock);
        try
        {
            Ready(pictures, 1);
            Prepare();
        }
        catch (const std::bad_alloc&)
        {
            return without;
        }
        const R result = f();
        anything.store(!things.empty(), std::memory_order_release);
        return result;
    }
};

Store::Store(std::uint64_t room, std::uint32_t windowWidth, std::uint32_t windowHeight) : book(new Book)
{
    book->room = room;
    book->window[0] = windowWidth;
    book->window[1] = windowHeight;
}
Store::~Store() = default;

Fault Store::StartFrame(std::uint64_t frame, bool inMenu) noexcept
{
    Book& b = *book;
    return b.Order(Fault::NoMemory,
                   [&]
                   {
                       if (frame <= b.frame)
                           return Fault::BadFrame;
                       b.ended.push_back({b.frame, b.now++});
                       const std::uint64_t last = b.frame;
                       b.frame = frame;
                       b.Late(last);
                       for (std::size_t i = 0; i < b.idle.size();)
                       {
                           Book::Picture& p = b.pictures[b.idle[i]];
                           if (inMenu)
                               p.idleSince = frame;
                           if (p.stays || p.idleSince + 2 > frame)
                               ++i;
                           else
                               b.Forget(i);
                       }
                       if (!b.Fits(0))
                       {
                           b.MakeRoom(0);
                           b.Shrink(0, false);
                       }
                       b.GiveMore();
                       return Fault::None;
                   });
}

void Store::CardDone(std::uint64_t frame) noexcept
{
    Book& b = *book;
    b.Order(false,
            [&]
            {
                std::size_t i = 0;
                while (i < b.ended.size() && b.ended[i].frame <= frame)
                    b.done = b.ended[i++].moment;
                b.ended.erase(b.ended.begin(), b.ended.begin() + static_cast<std::ptrdiff_t>(i));
                b.Release();
                return true;
            });
}

void Store::SetRoom(std::uint64_t room) noexcept
{
    const std::lock_guard<std::mutex> locked(book->lock);
    book->room = room;
}

Given Store::Want(const Shape& shape, From from) noexcept
{
    Book& b = *book;
    return b.Order(Given{NO_PICTURE, Fault::NoMemory},
                   [&] { return b.New(shape, from == From::File ? Book::Role::File : Book::Role::Game, false); });
}

Fault Store::Open(Id picture) noexcept
{
    const std::lock_guard<std::mutex> locked(book->lock);
    Book::Picture* p = book->Find(picture);
    if (!p)
        return Fault::NoSuchPicture;
    ++p->open;
    return Fault::None;
}

Fault Store::Close(Id picture, std::uint32_t part) noexcept
{
    Book& b = *book;
    return b.Order(Fault::NoMemory,
                   [&]
                   {
                       Book::Picture* p = b.Find(picture);
                       if (!p)
                           return Fault::NoSuchPicture;
                       if (p->open == 0)
                           return Fault::NotOpen;
                       --p->open;
                       // With one part, all its points are here: a good moment to try again.
                       if (p->standIn && p->role == Book::Role::Game && p->shape.sizes * p->shape.sides == 1)
                           b.Place(*p);
                       if (p->image == 0 || p->standIn)
                           return p->standIn ? Fault::NoRoom : Fault::None;
                       Thing& t = b.Add(Do::Fill, picture, p->image);
                       t.from = p->role == Book::Role::File ? From::File : From::Game;
                       t.target = p->role == Book::Role::Target;
                       t.part = part;
                       t.skipped = p->skipped;
                       t.shape = Without(p->shape, p->skipped);
                       p->moment = b.now;
                       p->batch = b.batch;
                       return Fault::None;
                   });
}

Fault Store::DrawnWith(const Id* pictures, std::size_t count) noexcept
{
    Book& b = *book;
    return b.Order(Fault::NoMemory,
                   [&]
                   {
                       // All are noted first, so that none of them gives way to another.
                       Fault fault = Fault::None;
                       bool fetch = false;
                       for (std::size_t i = 0; i < count; ++i)
                           if (Book::Picture* p = b.Find(pictures[i]))
                           {
                               b.Draw(*p);
                               fetch |= p->image == 0 || p->standIn;
                           }
                           else if (pictures[i] != NO_PICTURE)
                               fault = Fault::NoSuchPicture;
                       for (std::size_t i = 0; fetch && i < count; ++i)
                           if (Book::Picture* p = b.Find(pictures[i]))
                               b.Fetch(*p);
                       return fault;
                   });
}

Fault Store::Drop(Id picture) noexcept
{
    Book& b = *book;
    return b.Order(Fault::NoMemory,
                   [&]
                   {
                       Book::Picture* p = b.Find(picture);
                       if (!p)
                           return Fault::NoSuchPicture;
                       const auto at = std::find(b.idle.begin(), b.idle.end(), b.SlotOf(*p));
                       if (at != b.idle.end())
                           b.idle.erase(at);
                       b.Remove(*p);
                       return Fault::None;
                   });
}

Given Store::Borrow(const Shape& asked, bool stays) noexcept
{
    Book& b = *book;
    return b.Order(Given{NO_PICTURE, Fault::NoMemory},
                   [&]
                   {
                       Shape shape = asked;
                       if (shape.width == WINDOW)
                           shape.width = b.window[0];
                       if (shape.height == WINDOW)
                           shape.height = b.window[1];
                       for (std::size_t i = 0; i < b.idle.size(); ++i)
                       {
                           const std::uint32_t slot = b.idle[i];
                           Book::Picture& p = b.pictures[slot];
                           if (!Same(p.shape, shape))
                               continue;
                           b.idle.erase(b.idle.begin() + static_cast<std::ptrdiff_t>(i));
                           p.borrowed = true;
                           p.stays |= stays;
                           return Given{b.IdOf(slot), Fault::None};
                       }
                       return b.New(shape, Book::Role::Target, stays);
                   });
}

Fault Store::GiveBack(Id picture) noexcept
{
    Book& b = *book;
    return b.Order(Fault::NoMemory,
                   [&]
                   {
                       Book::Picture* p = b.Find(picture);
                       if (!p)
                           return Fault::NoSuchPicture;
                       if (p->role != Book::Role::Target)
                           return Fault::NotATarget;
                       if (!p->borrowed)
                           return Fault::NotBorrowed;
                       p->borrowed = false;
                       p->idleSince = b.frame;
                       if (p->standIn) // The next borrower should get a better one.
                           b.Remove(*p);
                       else
                           b.idle.push_back(b.SlotOf(*p));
                       return Fault::None;
                   });
}

Fault Store::Pass(const Id* into, std::size_t intoCount, Id depth, const Id* reads, std::size_t readCount) noexcept
{
    Book& b = *book;
    return b.Order(Fault::NoMemory,
                   [&]
                   {
                       const Book::Picture* deep = depth == NO_PICTURE ? nullptr : b.Find(depth);
                       if (depth != NO_PICTURE && !deep)
                           return Fault::NoSuchPicture;
                       for (std::size_t i = 0; i <= intoCount; ++i)
                       {
                           const Id id = i < intoCount ? into[i] : depth;
                           if (id == NO_PICTURE)
                               continue;
                           const Book::Picture* p = b.Find(id);
                           if (!p)
                               return Fault::NoSuchPicture;
                           if (p->role != Book::Role::Target)
                               return Fault::NotATarget;
                           if (!p->borrowed)
                               return Fault::NotBorrowed;
                           if (deep && (deep->shape.width < p->shape.width || deep->shape.height < p->shape.height))
                               return Fault::DepthTooSmall;
                           if (std::find(reads, reads + readCount, id) != reads + readCount)
                               return Fault::ReadsItsTarget;
                       }
                       for (std::size_t i = 0; i < readCount; ++i)
                       {
                           const Book::Picture* p = b.Find(reads[i]);
                           if (!p && reads[i] != NO_PICTURE)
                               return Fault::NoSuchPicture;
                           if (p && p->role == Book::Role::Target && !p->borrowed)
                               return Fault::NotBorrowed;
                       }
                       for (std::size_t i = 0; i <= intoCount; ++i)
                           if (Book::Picture* p = b.Find(i < intoCount ? into[i] : depth))
                               b.Draw(*p);
                       for (std::size_t i = 0; i < readCount; ++i)
                           if (Book::Picture* p = b.Find(reads[i]))
                               b.Draw(*p);
                       for (std::size_t i = 0; i < readCount; ++i)
                           if (Book::Picture* p = b.Find(reads[i]))
                               b.Fetch(*p);
                       return Fault::None;
                   });
}

Fault Store::ReadBack(Id picture) noexcept
{
    Book& b = *book;
    return b.Order(Fault::NoMemory,
                   [&]
                   {
                       Book::Picture* p = b.Find(picture);
                       if (!p)
                           return Fault::NoSuchPicture;
                       if (p->image == 0)
                           return Fault::NotOnCard;
                       Thing& t = b.Add(Do::ReadBack, picture, p->image);
                       t.shape =
                           p->standIn ? Shape{1, 1, p->shape.kind, 1, p->shape.sides} : Without(p->shape, p->skipped);
                       t.standIn = p->standIn;
                       t.target = p->role == Book::Role::Target;
                       p->moment = b.now;
                       p->batch = b.batch;
                       const bool again = b.readBackIn != NEVER && b.readBackIn + 1 == b.frame;
                       b.readBackIn = b.frame;
                       return again ? Fault::ReadBackAgain : Fault::None;
                   });
}

void Store::NewWindow(std::uint32_t width, std::uint32_t height) noexcept
{
    Book& b = *book;
    b.Order(false,
            [&]
            {
                b.window[0] = width;
                b.window[1] = height;
                b.idle.clear();
                for (Book::Picture& p : b.pictures)
                    if (p.there && p.role == Book::Role::Target)
                        b.Remove(p);
                return true;
            });
}

bool Store::Waiting() const noexcept { return book->anything.load(std::memory_order_acquire); }

Fault Store::Take(std::vector<Thing>& to) noexcept
{
    const std::lock_guard<std::mutex> locked(book->lock);
    try
    {
        to.assign(book->things.begin(), book->things.end());
    }
    catch (const std::bad_alloc&)
    {
        return Fault::NoMemory;
    }
    book->things.clear();
    ++book->batch;
    book->anything.store(false, std::memory_order_release);
    return Fault::None;
}

Totals Store::Count() const noexcept
{
    const Book& b = *book;
    const std::lock_guard<std::mutex> locked(b.lock);
    Totals t{};
    for (const Book::Picture& p : b.pictures)
        if (p.there)
        {
            ++t.pictures;
            t.away += p.image == 0;
            t.standIns += p.standIn;
            t.smaller += p.skipped > 0;
        }
    t.wantedBytes = b.wantedBytes;
    t.cardBytes = b.cardBytes;
    t.waitingBytes = b.waitingBytes;
    t.refused = b.refused;
    t.waits = b.waits;
    return t;
}
} // namespace picture_store
} // namespace septim
