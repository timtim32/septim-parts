// The scenes of the describing side: the start of a measured case as text.
#ifndef SEPTIM_BODIES_TOOLS_SCENE_H
#define SEPTIM_BODIES_TOOLS_SCENE_H

#include "septim/bodies/World.h"

#include <istream>
#include <string>
#include <vector>

namespace scene
{
constexpr float FILE_UNIT = 6.99904f; // Game units in one length of the files.

struct Item
{
    std::string reference, name;
    int layer = 0;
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
    int left = 0;            // Lines of a kind that this step of the part does not know.
};

// What is wrong, or nothing.
std::string Read(std::istream& in, Scene& scene);
} // namespace scene

#endif
