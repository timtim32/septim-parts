// A ring of interleaved samples with a fixed size. One thread uses it.
#ifndef SEPTIM_MOVIE_SAMPLE_QUEUE_H
#define SEPTIM_MOVIE_SAMPLE_QUEUE_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace septim::movie
{
class SampleQueue
{
public:
    struct Span
    {
        std::int16_t* samples;
        std::size_t frames;
    };

    void Allocate(std::size_t frames, int channels)
    {
        channels_ = static_cast<std::size_t>(channels);
        capacity_ = frames;
        samples_.resize(frames * channels_);
    }

    std::size_t Size() const { return size_; }

    // The free space and the oldest samples, each as far as it lies in one piece.
    Span Free()
    {
        const std::size_t end = (first_ + size_) % capacity_;
        return {samples_.data() + end * channels_, std::min(capacity_ - size_, capacity_ - end)};
    }
    Span Oldest() { return {samples_.data() + first_ * channels_, std::min(size_, capacity_ - first_)}; }

    void Added(std::size_t frames) { size_ += frames; }
    void AddSilence(std::size_t frames)
    {
        std::fill_n(Free().samples, frames * channels_, std::int16_t{0});
        Added(frames);
    }
    void RemoveOldest(std::size_t frames)
    {
        first_ = (first_ + frames) % capacity_;
        size_ -= frames;
    }
    void RemoveNewest(std::size_t frames) { size_ -= frames; }

private:
    std::vector<std::int16_t> samples_;
    std::size_t channels_ = 1;
    std::size_t capacity_ = 1;
    std::size_t first_ = 0;
    std::size_t size_ = 0;
};
} // namespace septim::movie

#endif
