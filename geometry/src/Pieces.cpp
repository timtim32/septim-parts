#include "septim/geometry/Pieces.h"

#include <algorithm>
#include <functional>

namespace septim::geometry
{
namespace
{
constexpr std::uint32_t MOST = 0x7FFFFFFF; // Cards take the first row as a number with a sign.
}

Pieces::Pieces(std::uint32_t perBuffer) : perBuffer_(std::clamp<std::uint32_t>(perBuffer, 1, MOST)) {}

std::uint32_t Pieces::NewSpan()
{
    if (!unused_.empty())
    {
        const std::uint32_t span = unused_.back();
        unused_.pop_back();
        spans_[span] = Span();
        return span;
    }
    spans_.emplace_back();
    return static_cast<std::uint32_t>(spans_.size() - 1);
}

void Pieces::NewBuffer(std::uint32_t size)
{
    std::uint32_t number = 0;
    while (number < buffers_.size() && buffers_[number].size != 0)
        ++number;
    if (number == buffers_.size())
        buffers_.emplace_back();
    const std::uint32_t span = NewSpan();
    spans_[span].buffer = number;
    spans_[span].count = size;
    spans_[span].state = State::Free;
    buffers_[number] = {size, 0, span};
    free_.insert(KeyOf(span));
}

std::optional<Piece> Pieces::Take(std::uint32_t count, std::uint64_t owner)
{
    if (count == 0 || count > MOST)
        return std::nullopt;
    auto best = free_.lower_bound({count, 0});
    if (best == free_.end())
    {
        NewBuffer(std::max(count, perBuffer_));
        best = free_.lower_bound({count, 0});
    }
    const std::uint32_t taken = best->second;
    free_.erase(best);
    if (spans_[taken].count > count)
    {
        const std::uint32_t rest = NewSpan();
        Span& t = spans_[taken];
        Span& r = spans_[rest];
        r.buffer = t.buffer;
        r.first = t.first + count;
        r.count = t.count - count;
        r.previous = taken;
        r.next = t.next;
        r.state = State::Free;
        if (r.next != NONE)
            spans_[r.next].previous = rest;
        t.next = rest;
        t.count = count;
        free_.insert(KeyOf(rest));
    }
    Span& t = spans_[taken];
    t.state = State::Taken;
    t.owner = owner;
    buffers_[t.buffer].used += count;
    return Piece{t.buffer, t.first, t.count, taken};
}

bool Pieces::GiveBack(const Piece& piece, std::uint64_t moment)
{
    if (piece.id >= spans_.size())
        return false;
    Span& s = spans_[piece.id];
    if (s.state != State::Taken || s.buffer != piece.buffer || s.first != piece.first || s.count != piece.count)
        return false;
    s.state = State::Waiting;
    waiting_.emplace_back(moment, piece.id);
    std::push_heap(waiting_.begin(), waiting_.end(), std::greater<>());
    return true;
}

void Pieces::Done(std::uint64_t moment)
{
    while (!waiting_.empty() && waiting_.front().first <= moment)
    {
        const std::uint32_t span = waiting_.front().second;
        std::pop_heap(waiting_.begin(), waiting_.end(), std::greater<>());
        waiting_.pop_back();
        Free(span);
    }
}

void Pieces::Free(std::uint32_t span)
{
    buffers_[spans_[span].buffer].used -= spans_[span].count;
    spans_[span].state = State::Free;
    // Takes the free neighbours in. The first of them stays.
    const auto join = [this](std::uint32_t left, std::uint32_t right)
    {
        Span& l = spans_[left];
        Span& r = spans_[right];
        l.count += r.count;
        l.next = r.next;
        if (l.next != NONE)
            spans_[l.next].previous = left;
        r = Span();
        unused_.push_back(right);
    };
    const std::uint32_t next = spans_[span].next, previous = spans_[span].previous;
    if (next != NONE && spans_[next].state == State::Free)
    {
        free_.erase(KeyOf(next));
        join(span, next);
    }
    if (previous != NONE && spans_[previous].state == State::Free)
    {
        free_.erase(KeyOf(previous));
        join(previous, span);
        span = previous;
    }
    free_.insert(KeyOf(span));
}

bool Pieces::Drop(std::uint32_t buffer)
{
    if (buffer >= buffers_.size() || buffers_[buffer].size == 0 || buffers_[buffer].used != 0)
        return false;
    const std::uint32_t span = buffers_[buffer].head; // The only one: all is free.
    free_.erase(KeyOf(span));
    spans_[span] = Span();
    unused_.push_back(span);
    buffers_[buffer] = Buffer();
    return true;
}

} // namespace septim::geometry
