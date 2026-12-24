#include "septim/jolt/Start.h"

#include <Jolt/Jolt.h>

#include <Jolt/Core/Factory.h>
#include <Jolt/RegisterTypes.h>

#include <mutex>

namespace septim
{
namespace jolt
{
void Start()
{
    static std::once_flag once;
    std::call_once(once,
                   []
                   {
                       if (JPH::Factory::sInstance != nullptr)
                           return;
                       JPH::RegisterDefaultAllocator();
                       JPH::Factory::sInstance = new JPH::Factory();
                       JPH::RegisterTypes();
                   });
}
} // namespace jolt
} // namespace septim
