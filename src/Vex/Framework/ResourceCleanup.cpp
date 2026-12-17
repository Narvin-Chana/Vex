#include "ResourceCleanup.h"

#include <type_traits>

#include <Vex/RHI/RHIAccelerationStructure.h>
#include <Vex/RHI/RHIBuffer.h>
#include <Vex/RHI/RHIObject.h>
#include <Vex/RHI/RHITexture.h>

namespace vex
{

// All underlying types of the ResourceCleanup must be move assignable.
static_assert(std::is_move_assignable_v<CleanupVariant>);

void CleanupResource(CleanupVariant&& resource, RHIDescriptorPool& descriptorPool)
{
    std::visit(
        [&descriptorPool](auto& val)
        {
            using T = std::remove_cvref_t<decltype(val)>;
            if constexpr (std::is_same_v<std::unique_ptr<RHIObject>, T>)
            {
                val.reset();
            }
            else
            {
                val->FreeBindlessHandles(descriptorPool);
                val->FreeAllocation();
                // Reset to free the resource, works with both std::unique_ptr and MaybeUninitialized.
                val.reset();
            }
        },
        resource);
}

} // namespace vex
