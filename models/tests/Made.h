// Makes the bytes of model files for the tests: every kind of block, filled with numbers by the description.
#ifndef SEPTIM_MODELS_TESTS_MADE_H
#define SEPTIM_MODELS_TESTS_MADE_H

#include "Fields.h"
#include "Memory.h"
#include "Reader.h"
#include "WriteBack.h"

#include <cstring>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

namespace septim::models::made
{
using Bytes = std::vector<std::uint8_t>;

struct Dice
{
    std::uint64_t state;
    std::uint32_t Roll(std::uint32_t sides)
    {
        state = state * 6364136223846793005u + 1442695040888963407u;
        return static_cast<std::uint32_t>(state >> 33) % sides;
    }
};

// Fills a block with numbers that a file could have, by the description. Counts are small.
class Maker
{
public:
    std::uint32_t version = 0, userVersion = 0, userVersion2 = 0;
    bool refused = false;

    Maker(Dice& dice, Memory& memory) : dice_(dice), memory_(memory) {}

    // The n-th link leads to block 0, whatever that is; the others lead nowhere. holds gets what each link may lead to.
    int wrong = -1;
    std::vector<bool (*)(Kind)> holds;

    // Links lead to these only: to earlier blocks, so that nothing contains itself, and of a kind that belongs there.
    void LinksTo(const std::vector<const Block*>& earlier) { earlier_ = &earlier; }

    template <class... T> void operator()(T&... values) { (One(values), ...); }
    void Flag(std::uint8_t& value) { value = static_cast<std::uint8_t>(dice_.Roll(2)); }
    void String(Text& text)
    {
        const std::uint32_t size = dice_.Roll(6);
        char* made = memory_.Take<char>(size);
        for (std::uint32_t i = 0; i < size; ++i)
            made[i] = static_cast<char>('a' + dice_.Roll(26));
        text = Text(made, size);
    }
    template <class T> void Many(Array<T>& array, std::uint64_t count)
    {
        T* made = Make<T>(count);
        for (std::uint64_t i = 0; i < count; ++i)
            One(made[i]);
        array = {made, static_cast<std::uint32_t>(count)};
    }
    template <class T, class... M> void Rows(Array<T>& array, std::uint64_t count, M T::*... members)
    {
        T* made = Make<T>(count);
        for (std::uint64_t i = 0; i < count; ++i)
            (One(made[i].*members), ...);
        array = {made, static_cast<std::uint32_t>(count)};
    }
    template <class T, class G> void List(Array<T>& array, std::uint64_t count, std::size_t, G fields)
    {
        T* made = Make<T>(count);
        for (std::uint64_t i = 0; i < count; ++i)
            fields(*this, made[i]);
        array = {made, static_cast<std::uint32_t>(count)};
    }
    template <class T, class G> void When(bool yes, const T*& pointer, G fields)
    {
        pointer = nullptr;
        if (!yes)
            return;
        T* made = Make<T>(1);
        fields(*this, *made);
        pointer = made;
    }
    template <class T, class G> void Maybe(const T*& pointer, G fields) { When(dice_.Roll(2) == 1, pointer, fields); }
    void Type(KeyType& type) { type = static_cast<KeyType>(1 + dice_.Roll(5)); }
    void Refuse(bool yes, const char*) { refused = refused || yes; }

private:
    template <class T> T* Make(std::uint64_t count)
    {
        T* made = memory_.Take<T>(count);
        for (std::uint64_t i = 0; i < count; ++i)
            new (made + i) T();
        return made;
    }
    template <class T> void One(T& value)
    {
        if constexpr (IsLink<T>)
        {
            value.block = static_cast<int>(holds.size()) == wrong ? 0 : -1;
            holds.push_back(&Holds<typename LinkedType<T>::Type>);
            for (std::size_t i = 0; i < earlier_->size(); ++i)
            {
                if (Holds<typename LinkedType<T>::Type>((*earlier_)[i]->kind) && dice_.Roll(3) == 0)
                    value.block = static_cast<std::int32_t>(i);
            }
        }
        else if constexpr (std::is_array_v<T>)
        {
            for (auto& one : value)
                One(one);
        }
        else if constexpr (std::is_same_v<T, std::uint16_t>)
            value = static_cast<std::uint16_t>(dice_.Roll(4) + (dice_.Roll(40) == 0 ? 0x1000 : 0)); // Tangents too.
        else if constexpr (std::is_same_v<T, std::uint8_t>)
            value = static_cast<std::uint8_t>(dice_.Roll(2));
        else if constexpr (std::is_integral_v<T> || std::is_enum_v<T>)
            value = static_cast<T>(dice_.Roll(4));
        else if constexpr (std::is_same_v<T, Triangle>)
            value = {1, 2, 3};
        else
        {
            // From 0 to 1, so that turning keys need no other signs and come back as they were.
            float numbers[sizeof(T) / sizeof(float)];
            for (float& number : numbers)
                number = static_cast<float>(dice_.Roll(2000)) / 2048.0f;
            std::memcpy(&value, numbers, sizeof(value));
        }
    }

    Dice& dice_;
    Memory& memory_;
    const std::vector<const Block*>* earlier_ = nullptr;
};

template <class T>
const Block* MakeBlock(Kind kind, Dice& dice, Memory& memory, const Model& model,
                       const std::vector<const Block*>& earlier, int wrong, std::vector<bool (*)(Kind)>* holds)
{
    for (;;)
    {
        Maker maker(dice, memory);
        maker.version = model.version;
        maker.userVersion = model.userVersion;
        maker.userVersion2 = model.userVersion2;
        maker.LinksTo(earlier);
        maker.wrong = wrong;
        T* block = memory.Take<T>(1);
        new (block) T();
        block->kind = kind;
        Fields(maker, *block);
        if (maker.refused)
            continue;
        if (holds)
            *holds = maker.holds;
        return block;
    }
}

inline const Block* MakeKind(Kind kind, Dice& dice, Memory& memory, const Model& model,
                             const std::vector<const Block*>& earlier, int wrong = -1,
                             std::vector<bool (*)(Kind)>* holds = nullptr)
{
    switch (kind)
    {
#define SEPTIM_MODELS_X(name, Struct)                                                                                  \
    case Kind::name:                                                                                                   \
        return MakeBlock<Struct>(kind, dice, memory, model, earlier, wrong, holds);
        SEPTIM_MODELS_KINDS(SEPTIM_MODELS_X)
#undef SEPTIM_MODELS_X
    default:
        return nullptr;
    }
}

struct FileVersion
{
    std::uint32_t version, user, user2;
};
inline constexpr FileVersion VERSIONS[] = {
    {Version(20, 0, 0, 5), 11, 11}, {Version(20, 0, 0, 4), 11, 11},  {Version(20, 0, 0, 4), 10, 11},
    {Version(20, 0, 0, 5), 0, 0},   {Version(10, 4, 0, 1), 10, 9},   {Version(10, 2, 0, 0), 10, 11},
    {Version(10, 2, 0, 0), 10, 6},  {Version(10, 1, 0, 106), 10, 5}, {Version(10, 1, 0, 101), 10, 4},
    {Version(10, 1, 0, 0), 0, 0},   {Version(10, 0, 1, 2), 0, 0},    {Version(10, 0, 1, 0), 0, 0},
    {Version(4, 2, 2, 0), 0, 0},    {Version(4, 2, 1, 0), 0, 0},
};

using Extras = std::vector<std::pair<std::size_t, const Block*>>;

// A file with every kind of block. extra: blocks that are put in as they are, each at its place.
inline Bytes EveryKind(const FileVersion& v, std::uint64_t seed, const Extras& extra = {})
{
    Dice dice{seed};
    Model model;
    model.memory = std::make_unique<Memory>(1 << 20, std::size_t{1} << 28);
    model.version = v.version;
    model.userVersion = v.user;
    model.userVersion2 = v.user2;
    model.headLine = "Gamebryo File Format, Version made up";
    std::vector<const Block*> blocks;
    const auto putExtra = [&]
    {
        for (const auto& [place, block] : extra)
        {
            if (place == blocks.size())
                blocks.push_back(block);
        }
    };
    for (std::uint16_t kind = 1; kind < static_cast<std::uint16_t>(Kind::Count); ++kind)
    {
        putExtra();
        blocks.push_back(MakeKind(static_cast<Kind>(kind), dice, *model.memory, model, blocks));
    }
    putExtra();
    model.blocks = {blocks.data(), static_cast<std::uint32_t>(blocks.size())};
    const Link root{0};
    model.roots = {&root, 1};
    return WriteBack(model);
}
} // namespace septim::models::made

#endif
