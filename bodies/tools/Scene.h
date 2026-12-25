// The scenes of the describing side: the start of a measured case as text.
#ifndef SEPTIM_BODIES_TOOLS_SCENE_H
#define SEPTIM_BODIES_TOOLS_SCENE_H

#include "septim/bodies/World.h"

#include <istream>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace scene
{
constexpr int DEAD = 8;               // The layer of limbs.
constexpr float FILE_UNIT = 6.99904f; // Game units in one length of the files.

struct Item
{
    std::string reference, name;
    int layer = 0;
    bool recorded = false; // Its way is known.
    std::vector<septim::bodies::Piece> pieces;
    septim::bodies::Body body; // Without its shape.
};

// Before this step a hand pulls a point of a body to a place in the world. In a step without one it has let go.
struct Hold
{
    int step = 0;
    std::string reference;
    septim::bodies::Vec to, point;
};

struct Scene
{
    std::vector<Item> items;
    std::vector<Hold> holds; // One step after the other.
    // `one` and `other` are filled in when the bodies are there. Below 0 is the world.
    struct Tie
    {
        int one = -1, other = -1;
        septim::bodies::Joint joint;
    };
    std::vector<Tie> ties;
    std::set<std::pair<int, int>> apart; // Never touch each other, the lower number first.
    int left = 0;                        // Lines of a kind that this step of the part does not know.
};

// What is wrong, or nothing.
std::string Read(std::istream& in, Scene& scene);

// Puts its bodies and joints into the world. What a body is called there is its number in the scene, for `user` too;
// what has no shape gets none. Says what is wrong, or nothing.
std::string Fill(septim::bodies::World& world, Scene& scene, std::vector<septim::bodies::BodyId>& all);
} // namespace scene

#endif
