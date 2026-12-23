#include "septim/models/Model.h"

#include "Fields.h"
#include "Memory.h"
#include "Reader.h"

#include <algorithm>
#include <cstring>
#include <exception>
#include <vector>

namespace septim::models
{
namespace
{

struct KindInfo
{
    Text name;
    std::uint32_t size; // In memory.
    Block* (*read)(Reader&, Kind);
};

template <class T> Block* ReadBlock(Reader& reader, Kind kind)
{
    T* block = reader.Take<T>(1);
    if (!block)
        return nullptr;
    new (block) T();
    block->kind = kind;
    Fields(reader, *block);
    return block;
}

constexpr KindInfo KINDS[] = {{"Unknown", sizeof(UnknownBlock), nullptr},
#define SEPTIM_MODELS_X(name, Struct) {#name, sizeof(Struct), &ReadBlock<Struct>},
                              SEPTIM_MODELS_KINDS(SEPTIM_MODELS_X)
#undef SEPTIM_MODELS_X
};
constexpr std::size_t KIND_COUNT = static_cast<std::size_t>(Kind::Count);
static_assert(sizeof(KINDS) / sizeof(KINDS[0]) == KIND_COUNT);

// The kinds in the order of their names, to find one quickly.
struct Sorted
{
    std::uint16_t kinds[KIND_COUNT - 1] = {};
};
constexpr Sorted Sort()
{
    Sorted sorted;
    for (std::size_t i = 1; i < KIND_COUNT; ++i)
    {
        std::size_t place = i - 1;
        for (; place > 0 && KINDS[i].name < KINDS[sorted.kinds[place - 1]].name; --place)
            sorted.kinds[place] = sorted.kinds[place - 1];
        sorted.kinds[place] = static_cast<std::uint16_t>(i);
    }
    return sorted;
}
constexpr Sorted SORTED = Sort();

Kind KindOf(Text name)
{
    const auto* begin = SORTED.kinds;
    const auto* end = begin + KIND_COUNT - 1;
    const auto* found =
        std::lower_bound(begin, end, name, [](std::uint16_t kind, Text n) { return KINDS[kind].name < n; });
    return found != end && KINDS[*found].name == name ? static_cast<Kind>(*found) : Kind::Unknown;
}

// How much memory a model may ask for: so much for each byte of its file, and so much anyway. The game's files need at
// most 3 for each byte.
constexpr std::size_t MOST_PER_BYTE = 8, MOST_ANYWAY = std::size_t{1} << 20;

// How many blocks someone may meet who goes through everything that a block contains. In the game's files each block
// stands in one place only, so there it is never more than the number of blocks, 3953 at most.
constexpr std::uint32_t MOST_INSIDE = 1000000;

// Around unknown blocks: how often each byte of the file may be looked at in all, and in how many places there may be
// unknown blocks. The second also keeps the stack small.
constexpr std::uint64_t MOST_LOOKS = 20, LOOKS_ANYWAY = 1 << 22;
constexpr int MOST_GUESSES = 200;

// A name in a palette goes on until a zero. No name of the game is longer than 63.
constexpr std::size_t LONGEST_NAME = 1024;

class FileReader
{
public:
    FileReader(const std::uint8_t* bytes, std::size_t size, const ReadSettings& settings, Model& model)
        : size_(size), settings_(settings), model_(model), memory_(*model.memory), in_(bytes, size, memory_)
    {
    }

    bool Read(std::string& error)
    {
        if (Header() && ReadBlocks(0, 0) && LaterLinks() && NoLoops())
        {
            Complete();
            if (in_.Good())
                return true;
        }
        error = "";
        const bool inBlock = block_ < kinds_.size();
        if (inBlock)
            error = "block " + std::to_string(block_) + " (" + std::string(NameAt(block_)) + "), ";
        if (!reason_ || place_ != NOWHERE)
            error += "byte " + std::to_string(reason_ ? place_ : in_.Place()) + ": ";
        error += reason_ ? reason_ : in_.Reason();
        return false;
    }

private:
    static constexpr std::size_t NOWHERE = static_cast<std::size_t>(-1);

    Text NameAt(std::size_t block) const
    {
        // Something that is not a name would only spoil the message.
        const Text name = names_[block];
        for (char c : name)
        {
            if (c < ' ' || c > '~')
                return "?";
        }
        return name.substr(0, 64);
    }

    bool Header()
    {
        std::size_t line = 0;
        const std::uint8_t* bytes = in_.At();
        while (line < size_ && line < 128 && bytes[line] != '\n')
            ++line;
        const Text text(reinterpret_cast<const char*>(bytes), line);
        // The game asks for these words, and takes the version from the number that follows. [code]
        if (line == size_ || line == 128 || text.find("File Format") == Text::npos)
        {
            in_.Fail("this is not a model file");
            return false;
        }
        in_.Characters(model_.headLine, static_cast<std::uint32_t>(line));
        std::uint8_t newLine = 0;
        in_(newLine, model_.version);
        const std::uint32_t v = in_.version = model_.version;
        const bool old = v <= Version(4, 2, 2, 0);
        in_.Refuse(v < Version(4, 2, 1, 0), "the version is too old for the game");
        in_.Refuse(v > Version(20, 0, 0, 5), "the version is too new for the game");
        in_.Refuse(!old && v < Version(10, 0, 1, 0), "a version that is not known");
        if (v >= Version(20, 0, 0, 4))
        {
            std::uint8_t littleEndian = 0;
            in_(littleEndian);
            in_.Refuse(littleEndian != 1, "a file for another kind of computer");
        }
        if (v >= Version(10, 1, 0, 0))
            in_(model_.userVersion);
        in_.userVersion = model_.userVersion;
        in_.Refuse(model_.userVersion > 11, "a user version that is too new for the game");
        std::uint32_t count = 0;
        in_(count);
        const bool second = HasSecond(v, model_.userVersion);
        if (second)
            in_(model_.userVersion2);
        in_.userVersion2 = model_.userVersion2;
        if (v == Version(10, 0, 1, 2))
            in_(model_.raw1);
        if (v == Version(10, 0, 1, 2) || second)
        {
            for (Text& maker : model_.madeBy)
            {
                std::uint8_t length = 0;
                in_(length);
                in_.Characters(maker, length);
            }
        }
        if (in_.Good() && count > in_.Left() / (old ? 4 : 2))
            in_.Fail("more blocks than fit in the file");
        if (!in_.Good())
            return false;
        named_ = old;
        zeros_ = !old && v <= Version(10, 1, 0, 106);
        kinds_.assign(count, Kind::Unknown);
        in_.Blocks(count, old ? nullptr : kinds_.data());
        names_.assign(count, Text());
        if (!old)
            Kinds(count);

        const Block** blocks = in_.Take<const Block*>(count);
        if (!blocks || !in_.Good())
            return Outside();
        std::memset(blocks, 0, count * sizeof(*blocks));
        model_.blocks = {blocks, count};
        blocks_ = blocks;
        return true;
    }

    void Kinds(std::uint32_t count)
    {
        std::uint16_t typeCount = 0;
        in_(typeCount);
        std::vector<Kind> types;
        std::vector<Text> typeNames;
        for (std::uint32_t i = 0; i < typeCount && in_.Good(); ++i)
        {
            Text name;
            in_.String(name);
            typeNames.push_back(name);
            types.push_back(KindOf(name));
        }
        Array<std::uint16_t> typeOf;
        in_.Many(typeOf, count);
        in_(model_.raw2);
        if (!in_.Good())
            return;
        for (std::uint32_t i = 0; i < count; ++i)
        {
            if (typeOf[i] >= types.size())
                return in_.Fail("a block of a kind that is not in the list");
            kinds_[i] = types[typeOf[i]];
            names_[i] = typeNames[typeOf[i]];
        }
        types_ = typeOf;
        typeCount_ = types.size();
    }

    // The message is not about a block.
    bool Outside()
    {
        block_ = kinds_.size();
        return false;
    }

    // Reads the blocks from this one on, and the end of the file. `guesses` is the number of places guessed so far.
    bool ReadBlocks(std::size_t block, int guesses)
    {
        for (; block < kinds_.size(); ++block)
        {
            block_ = block;
            const std::size_t from = in_.Place(); // With the name or the zero that older blocks begin with.
            if (named_)
            {
                Text name;
                in_.String(name);
                names_[block] = name;
                kinds_[block] = KindOf(name);
            }
            if (zeros_ && !ZeroIsLater(in_.version, kinds_[block]))
            {
                std::uint32_t zero = 0;
                in_(zero);
                in_.Refuse(zero != 0, "a block that does not begin with zero");
            }
            if (!in_.Good())
                return false;
            if (kinds_[block] == Kind::Unknown)
                return settings_.guess ? Search(block, guesses) : NotKnown(block, "a kind that is not known");
            in_.Floats(kinds_[block] < Kind::bhkCollisionObject);
            Block* made = KINDS[static_cast<std::size_t>(kinds_[block])].read(in_, kinds_[block]);
            if (!in_.Good())
                return false;
            made->from = static_cast<std::uint32_t>(from);
            made->size = static_cast<std::uint32_t>(in_.Place() - from);
            blocks_[block] = made;
        }
        block_ = block;
        Counted(in_, model_.roots);
        if (in_.Left() != 0)
        {
            // Not after a guess: that the end fits is what shows that the guess was right.
            in_.Refuse(guesses != 0, "the file goes on after its end");
            in_.Many(model_.rest, in_.Left());
        }
        return in_.Good();
    }

    // The file does not say how long a block is. So for a block of an unknown kind each place after it is tried, until
    // the rest of the file can be read from there to its last byte, with likely values.
    bool Search(std::size_t block, int guesses)
    {
        if (guesses != 0)
            return SearchOnce(block, guesses);
        // Most kinds always have the same length. Asking that first of all blocks of one unknown kind is quick, and
        // keeps a mistake in one of them from being made good by a mistake in the next.
        const std::size_t start = in_.Place();
        const Memory::Mark mark = memory_.Now();
        for (const bool equal : {true, false})
        {
            if (equal && named_)
                continue;
            equal_ = equal;
            lengths_.assign(equal ? typeCount_ : 0, NOWHERE);
            looks_ = 0;
            in_.GoTo(start);
            in_.Judged({0, 0});
            if (SearchOnce(block, guesses))
                return true;
            memory_.Back(mark);
        }
        // The message is about the first unknown block, not about the last guess.
        in_.GoTo(start);
        return NotKnown(block, "a kind that is not known, and the next block cannot be found");
    }

    bool NotKnown(std::size_t block, const char* reason)
    {
        block_ = block;
        place_ = in_.Place();
        reason_ = reason;
        return false;
    }

    bool SearchOnce(std::size_t block, int guesses)
    {
        const std::size_t start = in_.Place();
        // Blocks of unknown kinds in a row are taken together: nothing says where the one ends and the other begins.
        std::size_t next = block + 1;
        bool oneKind = true;
        while (!named_ && next < kinds_.size() && kinds_[next] == Kind::Unknown)
            oneKind = types_[next++] == types_[block] && oneKind;
        if (guesses >= MOST_GUESSES)
            return false;

        // In a row of n equal blocks the place moves by n bytes at a time.
        std::size_t* length = equal_ && oneKind ? &lengths_[types_[block]] : nullptr;
        const std::size_t step = length ? next - block : 1;
        const std::size_t zeros = length && zeros_ ? 4 * (step - 1) : 0;
        const bool known = length && *length != NOWHERE;
        const std::uint64_t most = size_ * MOST_LOOKS + LOOKS_ANYWAY;
        const Memory::Mark mark = memory_.Now();
        in_.Strict(true);
        const Reader::Judgement judged = in_.Judged();
        for (std::size_t n = known ? *length : 0; looks_ < most; ++n)
        {
            if (n > size_ || n * step + zeros > size_ - start)
                break;
            const std::size_t place = start + n * step + zeros;
            if (length)
                *length = n;
            in_.GoTo(place);
            const bool found = ReadBlocks(next, guesses + 1);
            looks_ += in_.Place() - place + 16;
            if (found)
            {
                in_.Strict(false);
                return Keep(block, next, start, place);
            }
            memory_.Back(mark);
            in_.Judged(judged);
            if (known)
                break;
        }
        if (length && !known)
            *length = NOWHERE;
        return false;
    }

    bool Keep(std::size_t block, std::size_t next, std::size_t start, std::size_t place)
    {
        in_.GoTo(start);
        for (std::size_t i = block; i < next; ++i)
        {
            UnknownBlock* unknown = in_.Take<UnknownBlock>(1);
            if (!unknown)
                return false;
            new (unknown) UnknownBlock();
            in_.Characters(unknown->kindName, 0);
            unknown->kindName = names_[i];
            unknown->from = static_cast<std::uint32_t>(i == block ? start : place);
            unknown->size = static_cast<std::uint32_t>(i == block ? place - start : 0);
            if (i == block)
                in_.Many(unknown->bytes, place - start);
            blocks_[i] = unknown;
            ++model_.unknown;
        }
        return in_.Good();
    }

    // Calls g with each link to a block that stands inside this one or after it, where whoever uses the model will go
    // on.
    template <class G> static void Inside(const Block* block, G g)
    {
        const auto all = [g](const auto& links)
        {
            for (Link link : links)
                g(link);
        };
        if (const auto* node = As<Node>(block))
            all(node->children);
        else if (const auto* controller = As<Controller>(block))
            g(controller->next);
        else if (const auto* extra = As<ExtraData>(block))
            g(extra->next);
        else if (const auto* list = As<ListShape>(block))
            all(list->shapes);
        else if (const auto* hulls = As<HullListShape>(block))
            all(hulls->shapes);
        else if (const auto* moved = As<TransformShape>(block))
            g(moved->shape);
        else if (const auto* swept = As<SweepShape>(block))
            g(swept->shape);
        else if (const auto* tree = As<TreeShape>(block))
            g(tree->shape);
        else if (const auto* collider = As<Collider>(block))
            g(collider->next);
    }

    // The links that were read before the kinds were known.
    bool LaterLinks()
    {
        for (const Reader::LaterLink& link : in_.Later())
        {
            const Kind kind = kinds_[static_cast<std::size_t>(link.block)];
            if (kind == Kind::Unknown || link.holds(kind))
                continue;
            // After the blocks come the roots: then it is about no block.
            block_ = 0;
            while (block_ < kinds_.size() && blocks_[block_]->from + blocks_[block_]->size <= link.place)
                ++block_;
            reason_ = Reader::WRONG_KIND;
            place_ = link.place;
            return false;
        }
        return true;
    }

    // So that nobody who goes through the model has to be afraid of going round for ever.
    bool NoLoops()
    {
        constexpr std::uint32_t BUSY = 0xFFFFFFFF;
        std::vector<std::uint32_t> inside(kinds_.size(), 0); // With the block itself. 0 is not looked at yet.
        std::vector<std::uint32_t> path;
        for (std::uint32_t start = 0; start < kinds_.size(); ++start)
        {
            if (inside[start] == 0)
                path.push_back(start);
            while (!path.empty())
            {
                const std::uint32_t block = path.back();
                block_ = block;
                const bool first = inside[block] == 0;
                if (!first && inside[block] != BUSY)
                {
                    path.pop_back(); // It was in the path twice, and is done.
                    continue;
                }
                inside[block] = BUSY;
                std::uint64_t count = 1;
                bool loop = false;
                Inside(blocks_[block],
                       [&](Link link)
                       {
                           if (link.block < 0)
                               return;
                           const std::uint32_t next = static_cast<std::uint32_t>(link.block);
                           if (first && inside[next] == 0)
                               path.push_back(next);
                           else if (inside[next] == BUSY)
                               loop = true;
                           else
                               count += inside[next];
                       });
                if (loop || count > MOST_INSIDE)
                {
                    reason_ = loop ? "it contains itself" : "it contains the same blocks too often";
                    return false;
                }
                if (path.back() == block)
                {
                    inside[block] = static_cast<std::uint32_t>(count);
                    path.pop_back();
                }
            }
        }
        return true;
    }

    // What a file of the newest version has, and an older one says in another way. After this all versions look the
    // same.
    void Complete()
    {
        // The model is not finished, and nobody else has it yet, so its blocks may change.
        for (std::size_t i = 0; i < kinds_.size(); ++i)
        {
            Block* block = const_cast<Block*>(blocks_[i]);
            if (block->kind == Kind::NiControllerSequence)
                FindNames(*static_cast<Sequence*>(block));
            else if (Holds<TransformData>(block->kind))
                ShortWay(static_cast<TransformData*>(block)->rotations);
            else if (block->kind == Kind::NiSkinInstance)
                FindPartition(*static_cast<SkinInstance*>(block));
            if (named_ && Holds<Named>(block->kind))
                FindExtraData(*static_cast<Named*>(block));
        }
    }

    void FindExtraData(Named& named)
    {
        std::vector<LinkTo<ExtraData>> all;
        // The chain ends: NoLoops saw to that.
        for (LinkTo<ExtraData> link = named.chain; const ExtraData* extra = model_.Get(link); link = extra->next)
            all.push_back(link);
        if (all.empty())
            return;
        auto* links = in_.Take<LinkTo<ExtraData>>(all.size());
        if (!links)
            return;
        std::copy(all.begin(), all.end(), links);
        named.extraData = {links, static_cast<std::uint32_t>(all.size())};
    }

    void FindPartition(SkinInstance& skin)
    {
        if (in_.version <= Version(10, 1, 0, 0))
        {
            if (const SkinData* data = model_.Get(skin.data))
                skin.partition = data->partition;
        }
        // The game says this about each such file, and shows it all the same. [code]
        if (in_.version >= Version(10, 1, 0, 0) && model_.userVersion < 11)
            model_.warning = "it has a skin from before user version 11";
    }

    // A turn and the same one with all signs turned round are equal, but the way between two of them is not.
    static void ShortWay(Keys<4>& keys)
    {
        float* numbers = const_cast<float*>(keys.numbers.data);
        for (std::size_t i = 0; i < keys.count; ++i)
        {
            float* turn = numbers + i * keys.stride + 1;
            const float* before = turn - keys.stride;
            if (i > 0 && turn[0] * before[0] + turn[1] * before[1] + turn[2] * before[2] + turn[3] * before[3] < 0)
            {
                for (int k = 0; k < 4; ++k)
                    turn[k] = -turn[k];
            }
        }
        for (std::size_t i = 0; i < keys.count; ++i)
        {
            float& real = numbers[i * keys.stride + 1];
            real = std::clamp(real, -1.0f, 1.0f); // Leaves what is no number as it is.
        }
    }

    // Puts the names that stand in a palette with what they belong to.
    void FindNames(Sequence& sequence) const
    {
        if (in_.version < Version(10, 2, 0, 0))
            return;
        for (std::size_t i = 0; i < sequence.targets.size(); ++i)
        {
            SequenceTarget& t = const_cast<SequenceTarget&>(sequence.targets[i]);
            const TextPalette* palette = model_.Get(t.palette);
            if (!palette)
                continue;
            const auto text = [palette](std::uint32_t at)
            {
                if (at >= palette->texts.size())
                    return Text();
                const Text rest = palette->texts.substr(at, LONGEST_NAME);
                return rest.substr(0, rest.find('\0'));
            };
            t.node = text(t.nodeAt);
            t.property = text(t.propertyAt);
            t.controllerKind = text(t.controllerAt);
            t.variable1 = text(t.variable1At);
            t.variable2 = text(t.variable2At);
        }
    }

    const std::size_t size_;
    const ReadSettings settings_;
    Model& model_;
    Memory& memory_;
    Reader in_;
    std::vector<Kind> kinds_;
    std::vector<Text> names_;
    Array<std::uint16_t> types_; // A number for the kind of each block, known or not.
    std::size_t typeCount_ = 0;
    const Block** blocks_ = nullptr;
    bool named_ = false; // Each block begins with its kind.
    bool zeros_ = false; // Each block begins with a zero.
    // For the search.
    std::uint64_t looks_ = 0;
    bool equal_ = false;
    std::vector<std::size_t> lengths_; // Of the unknown kinds, in bytes.
    // For the message.
    std::size_t block_ = 0;
    std::size_t place_ = NOWHERE;
    const char* reason_ = nullptr;
};

} // namespace

Model::Model() = default;
Model::~Model() = default;

Text NameOf(Kind kind) { return kind < Kind::Count ? KINDS[static_cast<std::size_t>(kind)].name : Text("Unknown"); }

std::vector<Triangle> TrianglesOf(const Array<std::uint16_t>& lengths, const Array<std::uint16_t>& points)
{
    std::vector<Triangle> triangles;
    triangles.reserve(points.size());
    std::size_t start = 0;
    for (std::uint16_t length : lengths)
    {
        for (std::size_t i = 2; i < length && start + i < points.size(); ++i)
        {
            const std::uint16_t a = points[start + i - 2], b = points[start + i - 1], c = points[start + i];
            triangles.push_back(i % 2 == 0 ? Triangle{a, b, c} : Triangle{b, a, c});
        }
        start += length;
    }
    return triangles;
}

std::unique_ptr<const Model> ReadModel(const void* bytes, std::size_t size, std::string& error,
                                       const ReadSettings& settings)
{
    try
    {
        auto model = std::make_unique<Model>();
        const std::size_t most = size > (static_cast<std::size_t>(-1) - MOST_ANYWAY) / MOST_PER_BYTE
                                     ? static_cast<std::size_t>(-1)
                                     : size * MOST_PER_BYTE + MOST_ANYWAY;
        model->memory = std::make_unique<Memory>(size * 2, most);
        FileReader reader(static_cast<const std::uint8_t*>(bytes), size, settings, *model);
        if (reader.Read(error))
            return model;
    }
    catch (const std::exception&) // Only when the computer has no memory left.
    {
        error = "there is not enough memory";
    }
    return nullptr;
}

} // namespace septim::models
