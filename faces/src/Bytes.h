// Takes values out of the bytes of a file. After the first mistake it takes nothing more, so whoever uses it may look
// only now and then, as long as nothing is asked for by a size that was not checked with Has.
#ifndef SEPTIM_FACES_BYTES_H
#define SEPTIM_FACES_BYTES_H

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace septim::faces
{
// Values stand in memory as in the file: little-endian. (There is no computer left with another order that the game
// runs on.)
class Bytes
{
public:
    Bytes(const std::uint8_t* bytes, std::size_t size) : at_(bytes), left_(bytes ? size : 0) {}

    bool Good() const { return good_; }
    std::uint64_t Left() const { return good_ ? left_ : 0; }

    // Whether there still are a x b x c bytes, however large each is.
    bool Has(std::uint64_t a, std::uint64_t b = 1, std::uint64_t c = 1)
    {
        if (a != 0 && b != 0 && c != 0 && (a > Left() || b > Left() / a || c > Left() / a / b))
            good_ = false;
        return good_;
    }
    void Skip(std::uint64_t a, std::uint64_t b = 1, std::uint64_t c = 1)
    {
        if (Has(a, b, c))
            Forward(static_cast<std::size_t>(a * b * c));
    }

    std::uint32_t Whole() { return One<std::uint32_t>(); }
    float Float() { return One<float>(); }

    // Puts `count` values behind those that `to` has.
    template <class T> void Many(std::vector<T>& to, std::uint64_t count)
    {
        if (!Has(count, sizeof(T)) || count == 0)
            return;
        const std::size_t had = to.size();
        to.resize(had + static_cast<std::size_t>(count));
        std::memcpy(to.data() + had, at_, static_cast<std::size_t>(count) * sizeof(T));
        Forward(static_cast<std::size_t>(count) * sizeof(T));
    }

    // The next `size` bytes as they are, or nothing when they are not there.
    const std::uint8_t* Here(std::uint64_t size)
    {
        if (!Has(size))
            return nullptr;
        const std::uint8_t* here = at_;
        Forward(static_cast<std::size_t>(size));
        return here;
    }

    // A length and that many letters. It ends at the first zero, or else at its last letter.
    std::string Text()
    {
        const std::uint32_t length = Whole();
        const std::uint8_t* letters = Here(length);
        if (!letters || length == 0)
            return {};
        const void* zero = std::memchr(letters, 0, length);
        return {reinterpret_cast<const char*>(letters),
                zero ? static_cast<std::size_t>(static_cast<const std::uint8_t*>(zero) - letters) : length};
    }

private:
    template <class T> T One()
    {
        T value{};
        if (Has(sizeof(T)))
        {
            std::memcpy(&value, at_, sizeof(T));
            Forward(sizeof(T));
        }
        return value;
    }
    void Forward(std::size_t size)
    {
        if (size == 0)
            return;
        at_ += size;
        left_ -= size;
    }

    const std::uint8_t* at_;
    std::size_t left_;
    bool good_ = true;
};
} // namespace septim::faces

#endif
