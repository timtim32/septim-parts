// The one book of all pictures on the graphics card. It is told what a program wants, and answers what must be done on
// the card: make, fill, throw away, and when. It never talks to a card itself. A program in C++14 can read this header.
#ifndef SEPTIM_PICTURE_STORE_STORE_H
#define SEPTIM_PICTURE_STORE_STORE_H

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace septim
{
namespace picture_store
{
// The number of a picture. It stays the same as long as the picture is wanted, whatever happens to it on the card.
using Id = std::uint32_t;
constexpr Id NO_PICTURE = 0;

// How a point is stored.
struct Kind
{
    std::uint32_t name; // Whatever the caller calls it, such as the number of a format in Vulkan.
    std::uint8_t bytes; // Of a point, or of a block of 4 x 4 points.
    bool blocks;        // DXT and the like.
};

constexpr std::uint32_t WINDOW = 0; // As a width or a height of a target: that of the window.

struct Shape
{
    std::uint32_t width, height;
    Kind kind;
    std::uint32_t sizes; // 1: only the picture itself. Each next one is half as wide and high.
    std::uint32_t sides; // 6 for reflections around.
};

// All sizes and sides together. 0 when there can be no such picture.
std::uint64_t BytesOf(const Shape& shape) noexcept;

enum class From : std::uint8_t
{
    File, // The caller can read it again at any moment. Only these give way when room runs short.
    Game  // Its points come once, through Open and Close.
};

enum class Fault : std::uint8_t
{
    None,
    NoRoom,   // Not a mistake of the caller. The picture is 1 x 1 for now, and can be used in every order.
    NoMemory, // Of the program itself, for the book. The order was not carried out.
    NoSuchPicture,
    BadShape,
    BadFrame, // A frame must have a higher number than the one before.
    NotOpen,
    NotATarget,
    NotBorrowed,
    ReadsItsTarget,
    NotOnCard,     // Only a picture from a file can be away. Nothing was read back: its points are in the file.
    DepthTooSmall, // Smaller than the picture that is drawn into with it.
    ReadBackAgain  // Carried out, but the frame before had one too, and each stops everything.
};
const char* TextOf(Fault fault) noexcept;

struct Given
{
    Id picture; // NO_PICTURE only for BadShape and NoMemory.
    Fault fault;
};

enum class Do : std::uint8_t
{
    Make,      // An empty image. From now on the picture is this one.
    Fill,      // Copy the points that the caller has for this part to the image, before anything that is drawn later.
    ThrowAway, // The image; the card is done with it.
    Wait, // Until the card is done with this frame. If it is the present one: hand in what there is so far, and wait.
    ReadBack // Copy the image to ordinary memory, and wait for that.
};

// One thing to do on the card. A Make with `from` File is filled by the caller too, from the file, with all sizes from
// `skipped` on: the file is read again when a picture comes back or changes its size. When a picture gets smaller, the
// ThrowAway of its old image and the Make of the new one come out of one Take, in this order and with the same
// `picture`. So a program can keep the old image a moment longer, and copy the smaller sizes from it instead.
struct Thing
{
    Do what;
    From from;
    bool target;
    bool standIn; // 1 x 1, because there was no room. Nothing to fill; any one colour will do.
    Id picture;
    std::uint32_t image;   // Its own number for each Make.
    std::uint32_t part;    // Fill: the number that came with Close.
    std::uint32_t skipped; // How many of the largest sizes are left out. Those are not in `shape` either.
    Shape shape;           // Of the image.
    std::uint64_t frame;   // Wait. 0: what was taken before the first frame began.
};

struct Totals
{
    std::uint32_t pictures;    // That are wanted,
    std::uint64_t wantedBytes; // and what they take at their full size.
    std::uint64_t cardBytes;   // What is on the card now, with what still waits to be thrown away.
    std::uint64_t waitingBytes;
    std::uint32_t smaller, away, standIns; // Pictures without their largest sizes, not on the card, and 1 x 1.
    std::uint64_t refused, waits;          // How often, since the beginning. Refused: targets and pictures of the game.
};

// Every order may come from any thread: each locks the book for a moment. The same orders in the same sequence give the
// same answers. One thread carries out the things to do, in their order.
class Store
{
public:
    // The room is in bytes. A small part of it is kept back for pictures of 1 x 1.
    Store(std::uint64_t room, std::uint32_t windowWidth, std::uint32_t windowHeight);
    ~Store();
    Store(const Store&) = delete;
    Store& operator=(const Store&) = delete;

    // ---- Frames ----

    // Numbers from 1 on, each higher than the last. In a menu no target is thrown away because nobody borrows it.
    Fault StartFrame(std::uint64_t frame, bool inMenu = false) noexcept;
    // With this frame and all before it. Never the present one.
    void CardDone(std::uint64_t frame) noexcept;
    // From the next frame on.
    void SetRoom(std::uint64_t room) noexcept;

    // ---- Pictures ----

    Given Want(const Shape& shape, From from) noexcept;
    // While it is open the caller writes points in memory of its own. That holds up nothing. Close gives a Fill, also
    // when the picture is drawn with already. `part` is the caller's own number, for a size and a side.
    Fault Open(Id picture) noexcept;
    Fault Close(Id picture, std::uint32_t part) noexcept;
    // In the present frame. Once per frame for each picture is enough. Take what is to do before the draw itself: a
    // picture that was thrown away for lack of room comes back here.
    Fault DrawnWith(const Id* pictures, std::size_t count) noexcept;
    // Not needed any more, also when it is open. The number means nothing after this.
    Fault Drop(Id picture) noexcept;

    // ---- Targets ----

    // Any that is free with this shape, or a new one. What is in it is worth nothing. It keeps its content as long as
    // it is not given back. After that it goes when nobody borrows it for a whole frame, unless one of its borrowers
    // said `stays`.
    Given Borrow(const Shape& shape, bool stays = false) noexcept;
    Fault GiveBack(Id picture) noexcept;
    // What a pass draws into, its depth picture and all other pictures that it reads. NO_PICTURE for none. Counts as
    // DrawnWith. With a fault nothing is noted, and the pass must not be drawn.
    Fault Pass(const Id* into, std::size_t intoCount, Id depth, const Id* reads, std::size_t readCount) noexcept;
    // Of any picture that is on the card.
    Fault ReadBack(Id picture) noexcept;
    // All targets are gone, borrowed or not. New ones are made when somebody asks.
    void NewWindow(std::uint32_t width, std::uint32_t height) noexcept;

    // ---- Answers ----

    // Whether there is anything to do. Costs nothing.
    bool Waiting() const noexcept;
    // Gives what there is to do since the last time, in place of what was in `things`. It belongs to the present frame:
    // carry it out before the next one starts. What comes too late for a frame waits for the next one.
    Fault Take(std::vector<Thing>& things) noexcept;

    Totals Count() const noexcept;

private:
    struct Book;
    std::unique_ptr<Book> book;
};
} // namespace picture_store
} // namespace septim

#endif
