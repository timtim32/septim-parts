// The two ways between what a world keeps and bytes. A list of what is kept is written once, for both.
#ifndef SEPTIM_BODIES_SAVING_H
#define SEPTIM_BODIES_SAVING_H

#include <Jolt/Jolt.h>

#include <Jolt/Physics/StateRecorder.h>

#include <cstdint>
#include <cstring>
#include <vector>

namespace septim
{
namespace bodies
{
class Out final : public JPH::StateRecorder
{
public:
    explicit Out(std::vector<std::uint8_t>& to) : bytes(to) {}
    void WriteBytes(const void* data, std::size_t size) override
    {
        const std::uint8_t* from = static_cast<const std::uint8_t*>(data);
        bytes.insert(bytes.end(), from, from + size);
    }
    void ReadBytes(void*, std::size_t) override {}
    bool IsEOF() const override { return false; }
    bool IsFailed() const override { return false; }

private:
    std::vector<std::uint8_t>& bytes;
};

// Behind its end it gives zeros, and says so.
class In final : public JPH::StateRecorder
{
public:
    In(const std::uint8_t* from, std::size_t many) : at(from), left(many) {}
    void WriteBytes(const void*, std::size_t) override {}
    void ReadBytes(void* data, std::size_t size) override
    {
        if (size > left)
        {
            std::memset(data, 0, size);
            left = 0;
            failed = true;
            return;
        }
        std::memcpy(data, at, size);
        at += size;
        left -= size;
    }
    bool IsEOF() const override { return failed; }
    bool IsFailed() const override { return failed; }
    std::size_t Left() const { return left; }

private:
    const std::uint8_t* at;
    std::size_t left;
    bool failed = false;
};

// `Writes` writes what it is given, `Reads` reads it.
struct Writes
{
    Out& stream;
    template <class T> void operator()(const T& value) const { stream.Write(value); }
    template <class T> void Count(const std::vector<T>& list) const
    {
        stream.Write(static_cast<std::uint32_t>(list.size()));
    }
};
struct Reads
{
    In& stream;
    template <class T> void operator()(T& value) const { stream.Read(value); }
    template <class T> void Count(std::vector<T>& list) const
    {
        std::uint32_t count = 0;
        stream.Read(count);
        list.clear();
        if (count <= stream.Left()) // Each takes a byte at least.
            list.resize(count);
    }
};
template <class Way, class List, class One> void Each(const Way& way, List& list, const One& one)
{
    way.Count(list);
    for (auto& it : list)
        one(it);
}
template <class Way, class List> void Each(const Way& way, List& list) { Each(way, list, way); }

template <class Way, class V> void Three(const Way& way, V& v)
{
    way(v.x);
    way(v.y);
    way(v.z);
}
} // namespace bodies
} // namespace septim

#endif
