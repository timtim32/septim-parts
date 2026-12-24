#include "Check.h"
#include "Table.h"

#include <algorithm>
#include <atomic>
#include <random>
#include <thread>

using namespace septim::picture_store;

namespace
{
constexpr Kind PLAIN{1, 4, false}, DXT5{2, 16, true}, DEPTH{3, 4, false};
constexpr std::uint64_t MB = 1000000;

Shape FileOf(std::uint32_t side)
{
    std::uint32_t sizes = 1;
    while (side >> sizes)
        ++sizes;
    return {side, side, DXT5, sizes, 1};
}
Shape TargetOf(std::uint32_t width, std::uint32_t height) { return {width, height, PLAIN, 1, 1}; }

// A store with the stand-in for the card behind it.
struct Both
{
    Store store;
    Table table;
    std::vector<Thing> things, all;
    std::uint64_t frame = 0;
    bool alone = true; // No other thread gives orders between two of ours.

    explicit Both(std::uint64_t room) : store(room, 100, 50), table(room) {}

    void CarryOut()
    {
        store.Take(things);
        for (const Thing& t : things)
            table.Do(t);
        all.insert(all.end(), things.begin(), things.end());
        if (alone)
            table.Compare(store.Count());
    }
    void Next(std::uint64_t late = 0, bool inMenu = false)
    {
        store.StartFrame(++frame, inMenu);
        table.StartFrame(frame);
        if (frame > 1 + late)
        {
            table.CardDone(frame - 1 - late);
            store.CardDone(frame - 1 - late);
        }
        CarryOut();
    }
    void Draw(Id id)
    {
        store.DrawnWith(&id, 1);
        CarryOut();
        table.Draw(id);
    }
    const Table::Image& ImageOf(Id id) { return table.images.at(table.present.at(id)); }
    bool OnlyStandInsWentOver()
    {
        for (const std::string& f : table.faults)
            check::Report(false, f.c_str(), __FILE__, __LINE__, "");
        return table.faults.empty();
    }
    bool Clean() { return OnlyStandInsWentOver() && CHECK_EQ(table.over, std::uint64_t{0}); }
};
} // namespace

TEST_CASE("bytes count all sizes and sides, and DXT in whole blocks")
{
    CHECK_EQ(BytesOf({512, 512, {1, 8, true}, 10, 1}), std::uint64_t{174776});
    CHECK_EQ(BytesOf({2048, 2048, DXT5, 12, 1}), std::uint64_t{5592432});
    CHECK_EQ(BytesOf({5, 3, DXT5, 1, 1}), std::uint64_t{32});
    CHECK_EQ(BytesOf({256, 256, PLAIN, 1, 6}), std::uint64_t{256 * 256 * 24});
    CHECK_EQ(BytesOf({0, 4, PLAIN, 1, 1}), std::uint64_t{0});
    CHECK_EQ(BytesOf({4, 4, PLAIN, 4, 1}), std::uint64_t{0}); // Only three sizes are possible.
    CHECK_EQ(BytesOf({4, 4, PLAIN, 0xFFFFFFFF, 1}), std::uint64_t{0});
    CHECK_EQ(BytesOf({1u << 31, 4, PLAIN, 1, 1}), std::uint64_t{0});
    Store store(MB, 1, 1);
    CHECK(store.Want({0, 4, PLAIN, 1, 1}, From::File).fault == Fault::BadShape);
}

TEST_CASE("throwing away waits until the card is done")
{
    Both b(100 * MB);
    b.Next();
    const Id drawn = b.store.Want(FileOf(256), From::File).picture,
             fresh = b.store.Want(FileOf(64), From::File).picture;
    const std::uint64_t full = BytesOf(FileOf(256)) + BytesOf(FileOf(64));
    b.CarryOut();
    b.Next(3);
    b.Draw(drawn); // In frame 2.
    CHECK(b.store.Drop(drawn) == Fault::None);
    CHECK(b.store.Drop(drawn) == Fault::NoSuchPicture);
    CHECK_EQ(b.store.Count().wantedBytes, BytesOf(FileOf(64)));
    b.Next(3); // 3
    b.Next(3); // 4
    b.Next(3); // 5: the card is done with 1.
    CHECK_EQ(b.store.Count().cardBytes, full);
    b.Next(3); // 6: with 2.
    CHECK_EQ(b.store.Count().cardBytes, BytesOf(FileOf(64)));
    // Made, filled and dropped in one frame: the card still has to fill it.
    const Id face = b.store.Want({32, 32, PLAIN, 6, 1}, From::Game).picture;
    b.store.Open(face);
    b.store.Close(face, 0);
    b.store.Drop(face);
    b.CarryOut();
    CHECK_EQ(b.table.fills, std::uint64_t{1});
    CHECK(b.store.Count().waitingBytes > 0);
    b.Next();
    CHECK_EQ(b.store.Count().waitingBytes, std::uint64_t{0});
    CHECK(fresh != face);
    CHECK(b.Clean());
}

TEST_CASE("a picture can be thrown away while it is open")
{
    Both b(100 * MB);
    b.Next();
    const Id shade = b.store.Want({64, 64, {5, 1, false}, 1, 1}, From::Game).picture;
    b.CarryOut();
    CHECK(b.store.Open(shade) == Fault::None);
    b.Next();
    b.Draw(shade); // Open, and drawn with all the same.
    b.Next();
    CHECK(b.store.Drop(shade) == Fault::None);
    CHECK(b.store.Close(shade, 0) == Fault::NoSuchPicture);
    b.CarryOut();
    CHECK_EQ(b.store.Count().cardBytes, std::uint64_t{0});
    const Id next = b.store.Want({64, 64, {5, 1, false}, 1, 1}, From::Game).picture;
    CHECK(next != shade); // The old number stays wrong.
    CHECK(b.store.Close(next, 0) == Fault::NotOpen);
    b.CarryOut();
    CHECK(b.Clean());
}

TEST_CASE("borrowing gives the same one again, and what nobody borrows goes")
{
    Both b(100 * MB);
    b.Next();
    const Shape shape = TargetOf(300, 200);
    const Id first = b.store.Borrow(shape).picture, second = b.store.Borrow(shape).picture;
    CHECK(first != second);
    CHECK(b.store.GiveBack(first) == Fault::None);
    CHECK(b.store.GiveBack(first) == Fault::NotBorrowed);
    Shape other = shape;
    other.kind = DEPTH;
    const Id third = b.store.Borrow(other).picture;
    CHECK(third != first);
    const Id again = b.store.Borrow(shape).picture;
    CHECK_EQ(again, first);
    b.store.GiveBack(first);
    b.Next(); // The whole of this frame nobody borrows it.
    CHECK_EQ(b.store.Count().pictures, 3u);
    b.Next();
    CHECK_EQ(b.store.Count().pictures, 2u);
    CHECK(b.store.GiveBack(first) == Fault::NoSuchPicture);
    // In a menu nothing goes, and a frame of the menu does not count after it.
    b.store.GiveBack(second);
    for (int i = 0; i < 5; ++i)
        b.Next(0, true);
    b.Next();
    CHECK_EQ(b.store.Count().pictures, 2u);
    b.Next();
    CHECK_EQ(b.store.Count().pictures, 1u);
    // One that stays.
    const Id kept = b.store.Borrow(shape, true).picture;
    b.store.GiveBack(kept);
    for (int i = 0; i < 5; ++i)
        b.Next();
    const Id keptAgain = b.store.Borrow(shape).picture;
    CHECK_EQ(keptAgain, kept);
    CHECK(b.Clean());
}

TEST_CASE("another window: all targets go, and new ones have the new size")
{
    Both b(100 * MB);
    b.Next();
    const Id file = b.store.Want(FileOf(128), From::File).picture;
    const Id screen = b.store.Borrow({WINDOW, WINDOW, PLAIN, 1, 1}, true).picture;
    b.store.GiveBack(b.store.Borrow(TargetOf(64, 64)).picture);
    b.CarryOut();
    CHECK_EQ(b.ImageOf(screen).shape.width, 100u);
    b.store.NewWindow(80, 60);
    CHECK_EQ(b.store.Count().pictures, 1u);
    CHECK(b.store.GiveBack(screen) == Fault::NoSuchPicture);
    b.CarryOut();
    const std::uint64_t makes = b.table.makes;
    b.Next();
    CHECK_EQ(b.table.makes, makes); // Nothing that nobody asked for.
    const Id larger = b.store.Borrow({WINDOW, WINDOW, PLAIN, 1, 1}).picture;
    b.CarryOut();
    CHECK_EQ(b.ImageOf(larger).shape.width, 80u);
    CHECK_EQ(b.ImageOf(larger).shape.height, 60u);
    b.Draw(file);
    CHECK(b.Clean());
}

TEST_CASE("a pass may not read what it draws into")
{
    Both b(100 * MB);
    b.Next();
    const Id colour = b.store.Borrow(TargetOf(100, 50)).picture, other = b.store.Borrow(TargetOf(100, 50)).picture;
    const Id depth = b.store.Borrow({100, 50, DEPTH, 1, 1}).picture,
             small = b.store.Borrow({64, 64, DEPTH, 1, 1}).picture;
    const Id file = b.store.Want(FileOf(128), From::File).picture;
    const Id good[] = {other, file, NO_PICTURE}, own[] = {file, colour}, deep[] = {depth};
    CHECK(b.store.Pass(&colour, 1, depth, good, 3) == Fault::None);
    CHECK(b.store.Pass(&colour, 1, NO_PICTURE, nullptr, 0) == Fault::None);
    CHECK(b.store.Pass(nullptr, 0, depth, good, 3) == Fault::None);
    CHECK(b.store.Pass(&colour, 1, depth, own, 2) == Fault::ReadsItsTarget);
    CHECK(b.store.Pass(&colour, 1, depth, deep, 1) == Fault::ReadsItsTarget);
    CHECK(b.store.Pass(&colour, 1, small, good, 2) == Fault::DepthTooSmall);
    CHECK(b.store.Pass(&file, 1, NO_PICTURE, nullptr, 0) == Fault::NotATarget);
    b.store.GiveBack(other);
    CHECK(b.store.Pass(&colour, 1, depth, good, 3) == Fault::NotBorrowed);
    CHECK(b.store.Pass(&other, 1, depth, nullptr, 0) == Fault::NotBorrowed);
    const Id wrong = 12345;
    CHECK(b.store.Pass(&wrong, 1, depth, nullptr, 0) == Fault::NoSuchPicture);
    CHECK(b.store.DrawnWith(&wrong, 1) == Fault::NoSuchPicture);
}

TEST_CASE("reading back every frame is noticed")
{
    Both b(100 * MB);
    b.Next();
    const Id target = b.store.Borrow(TargetOf(100, 50)).picture;
    const Fault first = b.store.ReadBack(target);
    b.CarryOut();
    CHECK(b.all.back().what == Do::ReadBack);
    b.Next();
    b.Next();
    const Fault later = b.store.ReadBack(target);
    b.Next();
    const Fault again = b.store.ReadBack(target);
    CHECK(first == Fault::None && later == Fault::None && again == Fault::ReadBackAgain);
    CHECK(b.store.StartFrame(2) == Fault::BadFrame);
}

TEST_CASE("when room runs short: free targets, old files, a smaller new one, smaller others")
{
    // Files of 1024 x 1024 take 1.4 MB.
    const std::uint64_t one = BytesOf(FileOf(1024));
    Both b(10 * one);
    b.Next();
    const Id old = b.store.Want(FileOf(1024), From::File).picture;
    std::vector<Id> used;
    for (int i = 0; i < 5; ++i)
        used.push_back(b.store.Want(FileOf(1024), From::File).picture);
    b.CarryOut();
    for (int i = 0; i < 600; ++i)
    {
        b.Next();
        for (const Id id : used)
            b.Draw(id);
    }
    const Id idle = b.store.Borrow(TargetOf(1024, 512)).picture; // 2.1 MB
    b.store.GiveBack(idle);
    b.CarryOut();
    b.Next();
    for (const Id id : used)
        b.Draw(id);
    // 6 files are there, and the target takes as much as one and a half. With two more it still fits.
    const Id a = b.store.Want(FileOf(1024), From::File).picture, c = b.store.Want(FileOf(1024), From::File).picture;
    b.CarryOut();
    CHECK_EQ(b.table.present.count(idle), std::size_t{1});
    const Id d = b.store.Want(FileOf(1024), From::File).picture;
    b.CarryOut();
    CHECK(b.store.GiveBack(idle) == Fault::NoSuchPicture);       // The target goes,
    CHECK_EQ(b.table.present.count(old), std::size_t{1});        // and nine files fit.
    const Id e = b.store.Want(FileOf(1024), From::File).picture; // The old one goes.
    b.CarryOut();
    CHECK_EQ(b.table.present.count(old), std::size_t{0});
    CHECK_EQ(b.store.Count().away, 1u);
    CHECK_EQ(b.store.Count().smaller, 0u);
    CHECK_EQ(b.table.waits, std::uint64_t{0});
    const Id f = b.store.Want(FileOf(1024), From::File).picture; // Itself smaller.
    b.CarryOut();
    CHECK_EQ(b.ImageOf(f).skipped, 1u);
    CHECK_EQ(b.ImageOf(f).shape.width, 512u);
    // Until nothing fits: then those that this frame did not draw with give way. All of them are drawn with or new.
    b.Next();
    const Id target = b.store.Borrow(TargetOf(1024, 1024)).picture; // 4.2 MB
    b.CarryOut();
    CHECK(!b.ImageOf(target).standIn);
    CHECK(b.store.Count().smaller > 1);
    b.Draw(old); // It comes back, in some size.
    CHECK_EQ(b.table.present.count(old), std::size_t{1});
    // Room again: all get their full size back, a few per frame.
    b.store.Drop(target);
    for (const Id id : {a, c, d, e})
        b.store.Drop(id);
    b.Next();
    const std::uint32_t smaller = b.store.Count().smaller;
    b.Next();
    CHECK(smaller <= 4 || b.store.Count().smaller + 4 >= smaller);
    for (int i = 0; i < 10; ++i)
        b.Next();
    CHECK_EQ(b.store.Count().smaller, 0u);
    CHECK_EQ(b.store.Count().refused, std::uint64_t{0});
    CHECK(b.Clean());
}

TEST_CASE("a target that cannot be made is one point, works everywhere, and comes later")
{
    Both b(10 * MB);
    b.Next();
    const Id first = b.store.Borrow(TargetOf(1500, 1500)).picture; // 9 MB
    const Given second = b.store.Borrow(TargetOf(1500, 1500));
    CHECK(second.picture != NO_PICTURE);
    CHECK(second.fault == Fault::NoRoom);
    b.CarryOut();
    CHECK(b.ImageOf(second.picture).standIn);
    CHECK_EQ(b.ImageOf(second.picture).shape.width, 1u);
    CHECK(b.store.Pass(&second.picture, 1, NO_PICTURE, &first, 1) == Fault::None);
    b.table.Draw(first);
    b.table.Draw(second.picture);
    CHECK(b.store.ReadBack(second.picture) == Fault::None);
    b.CarryOut();
    const Given shade = b.store.Want({2000, 1000, {5, 1, false}, 1, 1}, From::Game); // 2 MB
    CHECK(shade.fault == Fault::NoRoom);
    b.store.Open(shade.picture);
    CHECK(b.store.Close(shade.picture, 0) == Fault::NoRoom);
    b.CarryOut();
    CHECK_EQ(b.store.Count().refused, std::uint64_t{2});
    b.store.Drop(first);
    b.Next();
    b.Next();
    // With one size its points come with Close, so then it can still be made. The target is too large beside the spare
    // room.
    b.store.Drop(second.picture);
    b.store.Open(shade.picture);
    CHECK(b.store.Close(shade.picture, 0) == Fault::None);
    b.CarryOut();
    CHECK(!b.ImageOf(shade.picture).standIn);
    b.store.Drop(shade.picture);
    b.Next();
    // The same for a target, by itself.
    const Id large = b.store.Borrow(TargetOf(1000, 1000)).picture, wide = b.store.Borrow(TargetOf(1300, 1300)).picture;
    b.CarryOut();
    CHECK(b.ImageOf(wide).standIn);
    b.store.Drop(large);
    b.Next();
    b.Next();
    CHECK(!b.ImageOf(wide).standIn);
    CHECK(b.Clean());
}

TEST_CASE("a target gets room from files that came in the same frame, but not from those that were drawn with")
{
    Both b(20 * MB);
    b.Next();
    std::vector<Id> files;
    for (int i = 0; i < 14; ++i)
        files.push_back(b.store.Want(FileOf(1024), From::File).picture); // 19.6 MB
    b.CarryOut();
    for (int i = 0; i < 4; ++i)
        b.Draw(files[static_cast<std::size_t>(i)]);
    const Given target = b.store.Borrow(TargetOf(1500, 1500)); // 9 MB
    CHECK(target.fault == Fault::None);
    b.CarryOut();
    CHECK(b.table.waits > 0); // The card must first finish what it was given.
    for (int i = 0; i < 4; ++i)
        CHECK_EQ(b.ImageOf(files[static_cast<std::size_t>(i)]).skipped, 0u);
    CHECK(b.Clean());
}

TEST_CASE("less room from outside: the store makes itself smaller")
{
    Both b(20 * MB);
    b.Next();
    std::vector<Id> files;
    for (int i = 0; i < 10; ++i)
        files.push_back(b.store.Want(FileOf(1024), From::File).picture); // 14 MB
    b.CarryOut();
    b.store.SetRoom(8 * MB);
    for (int i = 0; i < 4; ++i)
        b.Next();
    CHECK(b.store.Count().cardBytes <= 8 * MB);
    CHECK_EQ(b.store.Count().away + b.store.Count().standIns, 0u);
    CHECK(b.Clean());
}

TEST_CASE("what is taken in a later frame than it was ordered in is busy in that frame")
{
    Both b(20 * MB);
    b.Next();
    const Id gone = b.store.Want(FileOf(256), From::File).picture, kept = b.store.Want(FileOf(256), From::File).picture;
    b.store.Drop(gone);
    b.Next(); // Only now the card makes and fills them.
    CHECK_EQ(b.table.images.size(), std::size_t{2});
    b.store.Drop(kept);
    b.CarryOut();
    CHECK_EQ(b.table.images.size(), std::size_t{2});
    b.Next();
    CHECK_EQ(b.table.images.size(), std::size_t{0});
    CHECK(b.Clean());
}

TEST_CASE("a wait halfway through a frame that is taken in the next one belongs to that one")
{
    Both b(20 * MB);
    b.Next();
    for (int i = 0; i < 14; ++i)
        b.store.Want(FileOf(1024), From::File);
    CHECK(b.store.Borrow(TargetOf(1500, 1500)).fault == Fault::None);
    b.Next(); // The card makes the files, and must be done with them before some of them go for the target.
    CHECK_EQ(b.table.waits, std::uint64_t{1});
    CHECK(b.table.throws > 0);
    CHECK(b.Clean());
}

TEST_CASE("a picture from a file that is not on the card cannot be read back")
{
    Both b(3 * MB);
    b.Next();
    const Id old = b.store.Want(FileOf(1024), From::File).picture;
    for (int i = 0; i < 601; ++i)
        b.Next();
    for (int i = 0; i < 2; ++i)
        b.store.Want(FileOf(1024), From::File);
    b.CarryOut();
    CHECK_EQ(b.table.present.count(old), std::size_t{0});
    for (int i = 0; i < 2; ++i) // It does not count as one that stopped everything.
    {
        CHECK(b.store.ReadBack(old) == Fault::NotOnCard);
        CHECK(!b.store.Waiting());
        b.Next();
    }
    b.Draw(old); // Then it is there.
    CHECK(b.store.ReadBack(old) == Fault::None);
    b.CarryOut();
    CHECK(b.Clean());
}

TEST_CASE("old files give way before the card is waited for, one by one, and it is waited for once in a frame")
{
    const std::uint64_t one = BytesOf(FileOf(1024));
    Both b(10 * one); // Nine fit beside the piece that is kept back.
    std::vector<Id> old, used;
    for (int i = 0; i < 4; ++i)
    {
        b.Next(2);
        old.push_back(b.store.Want(FileOf(1024), From::File).picture);
    }
    for (int i = 0; i < 4; ++i)
        used.push_back(b.store.Want(FileOf(1024), From::File).picture);
    b.CarryOut();
    for (int i = 0; i < 605; ++i)
    {
        b.Next(2);
        for (const Id id : used)
            b.Draw(id);
    }
    b.Next(2);
    b.store.Drop(used[0]);
    b.store.Drop(used[1]);
    CHECK_EQ(b.store.Count().waitingBytes, 2 * one);
    const auto want = [&]
    {
        const Id id = b.store.Want(FileOf(1024), From::File).picture;
        b.CarryOut();
        return id;
    };
    const auto skippedOfNew = [&] { return b.ImageOf(want()).skipped; };
    const Id first = want();
    CHECK_EQ(b.store.Count().away, 0u);
    for (std::uint32_t i = 0; i < 4; ++i)
    {
        const std::uint32_t skipped = skippedOfNew(); // CHECK_EQ would ask twice.
        CHECK_EQ(skipped, 0u);
        CHECK_EQ(b.store.Count().away, i + 1);
        CHECK_EQ(b.table.present.count(old[i]), std::size_t{0}); // The one that was unseen longest.
    }
    CHECK_EQ(b.table.waits, std::uint64_t{0});
    // No old ones are left: now the card must be waited for, and that comes before a smaller picture.
    std::uint32_t skipped = skippedOfNew();
    CHECK_EQ(skipped, 0u);
    CHECK_EQ(b.table.waits, std::uint64_t{1});
    skipped = skippedOfNew();
    CHECK_EQ(skipped, 0u);
    // What this frame has made is busy until it is done. No second wait for that.
    b.store.Drop(first);
    skipped = skippedOfNew();
    CHECK_EQ(skipped, 1u);
    CHECK_EQ(b.table.waits, std::uint64_t{1});
    CHECK(b.Clean());
}

TEST_CASE("a picture that gets smaller is thrown away and made again in one Take")
{
    Both b(10 * BytesOf(FileOf(1024)));
    b.Next();
    for (int i = 0; i < 9; ++i)
        b.store.Want(FileOf(1024), From::File);
    b.CarryOut();
    b.Next(1); // The card is not done with them yet.
    b.store.Borrow(TargetOf(1024, 1024));
    b.CarryOut();
    int smaller = 0;
    for (std::size_t i = 0; i < b.things.size(); ++i)
    {
        const Thing& made = b.things[i];
        if (made.what != Do::Make || made.skipped == 0)
            continue;
        ++smaller;
        CHECK(std::any_of(b.things.begin(), b.things.begin() + static_cast<std::ptrdiff_t>(i),
                          [&](const Thing& t) { return t.what == Do::ThrowAway && t.picture == made.picture; }));
    }
    CHECK(smaller > 1);
    CHECK(b.Clean());
}

TEST_CASE("so many pictures come and go in one frame that not even 1 x 1 fits")
{
    Both b(MB);
    b.Next();
    for (int i = 0; i < 1000; ++i)
    {
        const Id id = b.store.Want(FileOf(256), From::File).picture;
        CHECK(id != NO_PICTURE);
        b.store.Drop(id);
        if (i % 7 == 0)
            b.CarryOut();
    }
    CHECK(b.table.waits > 0);
    b.Next();
    b.Next();
    CHECK_EQ(b.store.Count().cardBytes, std::uint64_t{0});
    CHECK(b.Clean());
}

TEST_CASE("a picture that is drawn with after a wait in the same frame stays until that frame is done")
{
    Both b(20 * MB);
    b.Next();
    const Id first = b.store.Want(FileOf(1024), From::File).picture;
    for (int i = 0; i < 13; ++i)
        b.store.Want(FileOf(1024), From::File);
    b.CarryOut();
    b.Draw(first);
    b.store.Borrow(TargetOf(1500, 1500));
    b.CarryOut();
    CHECK(b.table.waits > 0);
    b.table.Draw(first);
    b.store.Drop(first);
    b.CarryOut();
    b.Next();
    CHECK(b.Clean());
}

TEST_CASE("random orders: the card is never asked what it cannot do, and the same orders give the same answers")
{
    for (std::uint32_t seed = 1; seed <= 12; ++seed)
    {
        std::vector<Thing> before;
        for (int round = 0; round < 2; ++round)
        {
            std::mt19937 random(seed);
            const auto below = [&](std::uint32_t n) { return static_cast<std::uint32_t>(random() % n); };
            const std::uint64_t room = (seed % 4 + 1) * 4 * MB, late = seed % 3;
            Both b(room);
            std::vector<Id> wanted, targets;
            for (int step = 0; step < 6000; ++step)
            {
                const std::uint32_t what = below(100);
                if (step == 0 || what < 12)
                    b.Next(late, below(20) == 0);
                else if (what < 35)
                    wanted.push_back(b.store.Want(FileOf(16u << below(7)), From::File).picture);
                else if (what < 42)
                {
                    const Id id = b.store.Want({64, 64, PLAIN, 1, 1}, From::Game).picture;
                    if (below(3))
                    {
                        b.store.Open(id);
                        b.store.Close(id, 0);
                    }
                    wanted.push_back(id);
                }
                else if (what < 50)
                {
                    const Given g = b.store.Borrow(TargetOf(64u << below(4), 128), below(5) == 0);
                    CHECK(g.picture != NO_PICTURE);
                    targets.push_back(g.picture);
                }
                else if (what < 60 && !targets.empty())
                {
                    const std::size_t i = below(static_cast<std::uint32_t>(targets.size()));
                    CHECK(b.store.GiveBack(targets[i]) == Fault::None);
                    targets.erase(targets.begin() + static_cast<std::ptrdiff_t>(i));
                }
                else if (what < 78 && !wanted.empty())
                    b.Draw(wanted[below(static_cast<std::uint32_t>(wanted.size()))]);
                else if (what < 82 && targets.size() > 1)
                {
                    CHECK(b.store.Pass(&targets[0], 1, NO_PICTURE, &targets[1], 1) == Fault::None);
                    b.CarryOut();
                    b.table.Draw(targets[0]);
                    b.table.Draw(targets[1]);
                }
                else if (what == 99 && below(10) == 0)
                {
                    b.store.NewWindow(100 + below(100), 100);
                    targets.clear();
                }
                else if (!wanted.empty() && (wanted.size() > 60 || what < 90))
                {
                    const std::size_t i = below(static_cast<std::uint32_t>(wanted.size()));
                    CHECK(b.store.Drop(wanted[i]) == Fault::None);
                    wanted.erase(wanted.begin() + static_cast<std::ptrdiff_t>(i));
                }
                if (below(3) == 0)
                    b.CarryOut();
            }
            for (const Id id : wanted)
                b.store.Drop(id);
            b.store.NewWindow(1, 1);
            for (int i = 0; i < 5; ++i)
                b.Next(late);
            const Totals t = b.store.Count();
            CHECK_EQ(t.pictures, 0u);
            CHECK_EQ(t.wantedBytes, std::uint64_t{0});
            CHECK_EQ(t.cardBytes, std::uint64_t{0});
            CHECK_EQ(b.table.bytes, std::uint64_t{0});
            CHECK(b.Clean());
            if (round == 0)
                before = b.all;
            else
            {
                bool same = before.size() == b.all.size();
                for (std::size_t i = 0; same && i < before.size(); ++i)
                    same = before[i].what == b.all[i].what && before[i].picture == b.all[i].picture &&
                           before[i].image == b.all[i].image && before[i].skipped == b.all[i].skipped;
                CHECK(same);
            }
        }
    }
}

// What came of a run on GitHub: the frames of this test ended before its threads, and all the rest came in one frame.
// It has nothing to do with threads. Whatever a frame draws with stays until that frame is done, also when it is
// dropped, and each picture has at least an image of 1 x 1. So thousands of those can go over the room, by their 16
// bytes each.
TEST_CASE("one frame draws with thousands of pictures and drops them: only those of 1 x 1 go over the room")
{
    Both b(MB);
    b.Next();
    constexpr std::uint64_t COUNT = 4000;
    for (std::uint64_t i = 0; i < COUNT; ++i)
    {
        const Id id = b.store.Want(FileOf(32u << i % 4), From::File).picture;
        b.Draw(id);
        b.store.Drop(id);
    }
    CHECK(b.table.over > 0 && b.table.over <= COUNT * 16);
    b.Next();
    b.Next();
    CHECK_EQ(b.store.Count().cardBytes, std::uint64_t{0});
    CHECK(b.OnlyStandInsWentOver());
}

// What came of another run on GitHub: the frame before drew with thousands of pictures and dropped them, and nobody
// took that before the next one began. Then their 1 x 1 cannot go yet and the room is still too small, so others get
// smaller. Each of those steps gives something back, but the first ones not enough.
TEST_CASE("pictures get smaller while those of 1 x 1 are still over the room")
{
    Both b(MB);
    b.Next();
    std::vector<Id> kept;
    for (int i = 0; i < 20; ++i)
        kept.push_back(b.store.Want(FileOf(64), From::File).picture);
    b.Next(1);
    for (const Id id : kept)
        b.Draw(id);
    for (int i = 0; i < 4000; ++i)
    {
        const Id id = b.store.Want(FileOf(32u << i % 4), From::File).picture;
        b.store.DrawnWith(&id, 1);
        b.store.Drop(id);
    }
    b.Next(1);
    CHECK(b.table.over > 0);
    CHECK(b.store.Count().smaller > 0);
    CHECK(b.OnlyStandInsWentOver());
}

// The threads begin together with the frames, or only after them: then all their orders come in one frame. Or the
// frames go on until the threads are ready.
TEST_CASE("orders from four threads")
{
    enum class Frames
    {
        Beside,
        Before,
        UntilTheEnd
    };
    for (const Frames when : {Frames::Beside, Frames::Before, Frames::UntilTheEnd})
        for (const std::uint64_t room : {50 * MB, 5 * MB})
        {
            Both b(room);
            b.alone = false;
            b.Next();
            std::atomic<bool> begin{when != Frames::Before};
            std::atomic<int> ready{0};
            std::vector<std::thread> threads;
            for (int t = 0; t < 4; ++t)
                threads.emplace_back(
                    [&b, &begin, &ready, t]
                    {
                        while (!begin)
                            std::this_thread::yield();
                        std::vector<Id> mine;
                        for (int i = 0; i < 2000; ++i)
                        {
                            mine.push_back(b.store.Want(FileOf(32u << (i + t) % 4), From::File).picture);
                            b.store.DrawnWith(mine.data(), mine.size());
                            if (mine.size() > 20)
                            {
                                b.store.Drop(mine.front());
                                mine.erase(mine.begin());
                            }
                        }
                        for (const Id id : mine)
                            b.store.Drop(id);
                        ++ready;
                    });
            for (int i = 0; i < 50 || (when == Frames::UntilTheEnd && ready < 4); ++i)
                b.Next();
            begin = true;
            for (std::thread& t : threads)
                t.join();
            b.CarryOut();
            b.alone = true;
            b.Next();
            CHECK_EQ(b.store.Count().cardBytes, std::uint64_t{0});
            CHECK(b.OnlyStandInsWentOver());
        }
}
