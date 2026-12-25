// The animals that were measured, for the tools and the tests. In the game it is the game that says all this.
#ifndef SEPTIM_WALKING_TOOLS_ANIMALS_H
#define SEPTIM_WALKING_TOOLS_ANIMALS_H

#include "septim/walking/Person.h"

namespace scene
{
struct Animal
{
    const char* name;
    float breadth; // Half of it.
    float length;  // On four legs, and otherwise 0.
    float step;    // Between what it was measured to take and what not, and otherwise that of a person.
};

// [measured] walking/BEHAVIOUR.md
constexpr Animal ANIMALS[] = {
    {"mudcrab", 15.9f, 84, 28.7f}, {"boar", 16.5f, 140, 28.7f}, {"wolf", 16.5f, 126, 30}, {"rat", 20, 112, 26},
    {"bear", 21.4f, 158, 28.7f},   {"horse", 36, 220, 28.7f},   {"imp", 16, 0, 20},       {"wisp", 20.4f, 0, 28.7f},
    {"ghost", 30, 0, 40},          {"wraith", 30, 0, 28.7f},    {"ogre", 51.8f, 0, 40}};

inline septim::walking::Settings Of(const Animal& animal)
{
    septim::walking::Settings its;
    its.shape = septim::walking::Shape::Of(animal.breadth, animal.length);
    its.shape.step = animal.step;
    its.leans = animal.length > 0;
    return its;
}
} // namespace scene

#endif
