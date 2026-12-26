// How much memory the test program asked for, so that a test can see that something asks for none, or not for too much.
#ifndef SEPTIM_SCENE_COUNT_MEMORY_H
#define SEPTIM_SCENE_COUNT_MEMORY_H

#include <cstddef>

struct Asked
{
    std::size_t times = 0, bytes = 0;
};

// Since the last call.
Asked MemoryAsked();

#endif
