// Takes values out of the bytes of a file, for Fields.h. After the first mistake it takes nothing more, so whoever uses
// it has to look only once, at the end.
#ifndef SEPTIM_MODELS_READER_H
#define SEPTIM_MODELS_READER_H

#include "Memory.h"

#include "septim/models/Model.h"

#include <cstring>
#include <limits>
#include <new>
#include <type_traits>
#include <vector>

namespace septim::models
{

// Values that stand in memory just as in the file: little-endian and without gaps. (There is no computer left with
// another order that the game runs on.)
template <class T>
inline constexpr bool IsPlain =
    std::is_arithmetic_v<T> || std::is_enum_v<T> || std::is_same_v<T, Link> || std::is_same_v<T, Vec2> ||
    std::is_same_v<T, Vec3> || std::is_same_v<T, Vec4> || std::is_same_v<T, Quat> || std::is_same_v<T, Color3> ||
    std::is_same_v<T, Color4> || std::is_same_v<T, Mat3> || std::is_same_v<T, Mat4> || std::is_same_v<T, Triangle>;
template <class T, std::size_t N> inline constexpr bool IsPlain<T[N]> = IsPlain<T>;
template <class T> inline constexpr bool IsPlain<LinkTo<T>> = true;

template <class T> struct LinkedType
{
    using Type = Block;
};
template <class T> struct LinkedType<LinkTo<T>>
{
    using Type = T;
};
template <class T> inline constexpr bool IsLink = std::is_base_of_v<Link, T>;

class Reader
{
public:
    std::uint32_t version = 0, userVersion = 0, userVersion2 = 0;

    Reader(const std::uint8_t* bytes, std::size_t size, Memory& memory)
        : begin_(bytes), at_(bytes), end_(bytes + size), memory_(memory)
    {
    }

    // ---- For Fields.h ----

    template <class... T> void operator()(T&... values)
    {
        static_assert((IsPlain<T> && ...));
        if (!Has((sizeof(T) + ...)))
            return;
        (One(values), ...);
        Settle();
    }

    void Flag(std::uint8_t& value)
    {
        (*this)(value);
        if (strict_ && value > 1)
            Fail("a yes or no that is neither");
    }

    void String(Text& text)
    {
        std::int32_t size = 0;
        (*this)(size);
        Characters(text, size > 0 ? static_cast<std::uint32_t>(size) : 0); // Below 0 is no text. [code]
    }

    void Characters(Text& text, std::uint32_t size)
    {
        Array<char> characters;
        Many(characters, size);
        text = Text(characters.data, characters.count);
    }

    template <class T> void Many(Array<T>& array, std::uint64_t count)
    {
        static_assert(IsPlain<T>);
        array = {};
        if (count == 0 || !HasMany(count, sizeof(T)))
            return;
        T* values = Take<T>(count);
        if (!values)
            return;
        std::memcpy(values, at_, static_cast<std::size_t>(count) * sizeof(T));
        if (strict_)
            Judge(values, static_cast<std::size_t>(count));
        if constexpr (IsLink<T>)
        {
            for (std::uint64_t i = 0; i < count; ++i)
                Look(values[i]);
        }
        if (!Good())
            return;
        at_ += static_cast<std::size_t>(count) * sizeof(T);
        array.data = values;
        array.count = static_cast<std::uint32_t>(count);
    }

    template <class T, class... M> void Rows(Array<T>& array, std::uint64_t count, M T::*... members)
    {
        static_assert((IsPlain<M> && ...));
        constexpr std::size_t row = (sizeof(M) + ...);
        array = {};
        if (count == 0 || !HasMany(count, row))
            return;
        T* values = Take<T>(count);
        if (!values)
            return;
        for (std::uint64_t i = 0; i < count; ++i)
        {
            T* value = new (values + i) T();
            (One(value->*members), ...);
        }
        Settle();
        array.data = values;
        array.count = static_cast<std::uint32_t>(count);
    }

    template <class T, class G> void List(Array<T>& array, std::uint64_t count, std::size_t least, G fields)
    {
        array = {};
        if (count == 0 || !HasMany(count, least))
            return;
        T* values = Take<T>(count);
        if (!values)
            return;
        for (std::uint64_t i = 0; i < count; ++i)
        {
            fields(*this, *new (values + i) T());
            if (!Good())
                return;
        }
        array.data = values;
        array.count = static_cast<std::uint32_t>(count);
    }

    template <class T, class G> void When(bool yes, const T*& pointer, G fields)
    {
        pointer = nullptr;
        if (!yes || !Good())
            return;
        if (T* value = Take<T>(1))
        {
            fields(*this, *new (value) T());
            pointer = value;
        }
    }

    template <class T, class G> void Maybe(const T*& pointer, G fields)
    {
        std::uint8_t yes = 0;
        Flag(yes);
        When(yes != 0, pointer, fields);
    }

    void Type(KeyType& type)
    {
        (*this)(type);
        if (type > KeyType::Step)
            Fail("keys of an unknown type");
    }

    void Refuse(bool yes, const char* reason)
    {
        if (yes)
            Fail(reason);
    }

    // ---- For whoever reads the file ----

    bool Good() const { return !reason_; }
    const char* Reason() const { return reason_; }
    std::size_t Place() const { return static_cast<std::size_t>((reason_ ? wrongAt_ : at_) - begin_); }
    std::size_t Left() const { return static_cast<std::size_t>(end_ - at_); }
    const std::uint8_t* At() const { return at_; }

    void Fail(const char* reason)
    {
        if (reason_)
            return;
        reason_ = reason;
        wrongAt_ = at_;
        fullEnd_ = end_;
        end_ = at_; // So that nothing more is read.
    }

    // Forgets a mistake and goes to another place.
    void GoTo(std::size_t place)
    {
        if (reason_)
            end_ = fullEnd_;
        reason_ = nullptr;
        at_ = begin_ + place;
        while (!later_.empty() && later_.back().place >= place)
            later_.pop_back(); // They were read by mistake.
    }

    // Links must lead to one of so many blocks, and to a kind that belongs there. kinds is null when they are not known
    // before the blocks are read: then the links are kept in Later, for whoever knows the kinds afterwards.
    void Blocks(std::uint32_t count, const Kind* kinds)
    {
        blocks_ = count;
        kinds_ = kinds;
    }
    struct LaterLink
    {
        std::size_t place; // About where it stands: at the link, or at the list it is in.
        std::int32_t block;
        bool (*holds)(Kind);
    };
    const std::vector<LaterLink>& Later() const { return later_; }
    static constexpr const char* WRONG_KIND = "a link to a block that does not belong there";

    // After a guess about the place: what is read must also be likely, not only possible.
    struct Judgement
    {
        std::uint64_t seen, odd;
    };
    void Strict(bool strict) { strict_ = strict; }
    // Whether the floats of what comes now say something. Those of collision blocks do not: they hold leftovers.
    void Floats(bool likely) { floats_ = likely; }
    Judgement Judged() const { return {seen_, odd_}; }
    void Judged(const Judgement& before)
    {
        seen_ = before.seen;
        odd_ = before.odd;
    }

    template <class T> T* Take(std::uint64_t count)
    {
        T* values = memory_.Take<T>(count);
        if (!values)
            Fail("the file asks for too much memory");
        return values;
    }

private:
    bool Has(std::size_t size)
    {
        if (Left() >= size)
            return true;
        Fail("the file ends too early");
        return false;
    }
    bool HasMany(std::uint64_t count, std::size_t size)
    {
        if (count <= Left() / size)
            return true;
        Fail("a list that is longer than the rest of the file");
        return false;
    }

    // Only after Has.
    template <class T> void One(T& value)
    {
        std::memcpy(&value, at_, sizeof(T));
        if constexpr (IsLink<T>)
            Look(value);
        at_ += sizeof(T);
        if (strict_)
            Judge(&value, 1);
    }
    // After a wrong link the end was moved to it, and One went on.
    void Settle()
    {
        if (reason_)
            at_ = end_;
    }
    template <class T> void Look(const T& link)
    {
        if (link.block == -1)
            return;
        if (static_cast<std::uint32_t>(link.block) >= blocks_) // Numbers below -1 are large ones here.
            Fail("a link to a block that does not exist");
        else if (!kinds_)
            later_.push_back({Place(), link.block, &Holds<typename LinkedType<T>::Type>});
        else if (kinds_[link.block] != Kind::Unknown && !Holds<typename LinkedType<T>::Type>(kinds_[link.block]))
            Fail(WRONG_KIND);
    }

    // Bytes read from a wrong place give floats that are almost, but not quite, zero, or are far too large. Real files
    // have a few of those too, so one in 200 is allowed.
    template <class T> void Judge(const T* values, std::size_t count)
    {
        if constexpr (std::is_same_v<T, char>)
        {
            for (std::size_t i = 0; i < count; ++i)
            {
                const unsigned char c = static_cast<unsigned char>(values[i]);
                if (c != 0 && (c < 9 || (c > 13 && c < 32)))
                    return Fail("a text with signs that no text has");
            }
        }
        else if constexpr (std::is_floating_point_v<std::remove_all_extents_t<T>> || std::is_class_v<T>)
        {
            if constexpr (!IsLink<T> && !std::is_same_v<T, Triangle>)
            {
                if (!floats_)
                    return;
                const auto* bytes = reinterpret_cast<const unsigned char*>(values);
                const std::size_t numbers = count * (sizeof(T) / sizeof(float));
                for (std::size_t i = 0; i < numbers; ++i)
                {
                    float number = 0;
                    std::memcpy(&number, bytes + i * sizeof(float), sizeof(float));
                    const float size = number < 0 ? -number : number;
                    const bool fine =
                        size == 0 || (size > 1e-30f && size < 1e30f) || size == std::numeric_limits<float>::max();
                    odd_ += fine ? 0 : 1;
                }
                seen_ += numbers;
                if (odd_ > 1 + seen_ / 200)
                    Fail("numbers that are not likely");
            }
        }
    }

    const std::uint8_t* begin_;
    const std::uint8_t* at_;
    const std::uint8_t* end_;
    const std::uint8_t* fullEnd_ = nullptr;
    const std::uint8_t* wrongAt_ = nullptr;
    const char* reason_ = nullptr;
    std::uint32_t blocks_ = 0;
    bool strict_ = false, floats_ = true;
    const Kind* kinds_ = nullptr;
    std::vector<LaterLink> later_;
    std::uint64_t seen_ = 0, odd_ = 0;
    Memory& memory_;
};

} // namespace septim::models

#endif
