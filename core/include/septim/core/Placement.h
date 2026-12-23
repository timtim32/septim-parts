// Where a thing stands: a point p goes to (turn * p) * size + move.
#ifndef SEPTIM_CORE_PLACEMENT_H
#define SEPTIM_CORE_PLACEMENT_H

#include "septim/core/Turn.h"

namespace septim
{
namespace core
{
struct Placement
{
    Matrix turn;
    Point3 move;
    float size;
};

inline Point3 operator*(const Placement& a, const Point3& p) { return a.turn * p * a.size + a.move; }

// b hangs under a: the same as placing with b and then with a.
inline Placement operator*(const Placement& a, const Placement& b)
{
    return {a.turn * b.turn, a.move + a.turn * b.move * a.size, a.size * b.size};
}

inline bool operator==(const Placement& a, const Placement& b)
{
    return a.turn == b.turn && a.move == b.move && a.size == b.size;
}
inline bool operator!=(const Placement& a, const Placement& b) { return !(a == b); }

// The way back, when the matrix only turns. Size 0 has none, and gives endless numbers and what is no number.
inline Placement Inverse(const Placement& a)
{
    Placement r;
    r.turn = Transpose(a.turn);
    r.size = 1 / a.size;
    r.move = r.turn * -a.move * r.size;
    return r;
}

// A placement of which each part may be missing, as model files hold it: such a part has NOTHING in its first number,
// and a turn has it in x. A new one misses everything.
constexpr float NOTHING = -LARGEST;

struct PartialPlacement
{
    Point3 move{NOTHING, NOTHING, NOTHING};
    Turn turn{NOTHING, NOTHING, NOTHING, NOTHING};
    float size = NOTHING;

    bool HasMove() const { return move.x != NOTHING; }
    bool HasTurn() const { return turn.x != NOTHING; }
    bool HasSize() const { return size != NOTHING; }

    // What is endless or no number is not taken over: the old value stays.
    void SetMove(const Point3& to) noexcept;
    void SetTurn(const Turn& to) noexcept;
    void SetSize(float to) noexcept;
};

// b hangs under a. A size or turn is there when both have it, and a move too. The move of b is made larger by the size
// of the outcome, and not by that of a as above: animations count on it.
PartialPlacement JoinUnder(const PartialPlacement& a, const PartialPlacement& b) noexcept;
// Every part by itself, when both have it: moves are added, the others multiplied.
PartialPlacement AddUp(const PartialPlacement& a, const PartialPlacement& b) noexcept;
// The way back of the whole, and that of each part by itself.
PartialPlacement InverseUnder(const PartialPlacement& a) noexcept;
PartialPlacement InverseParts(const PartialPlacement& a) noexcept;
} // namespace core
} // namespace septim

#endif
