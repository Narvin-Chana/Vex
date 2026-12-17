#pragma once

#include <memory>
#include <variant>

#include <Vex/Core/Utility/MaybeUninitialized.h>

#include <Vex/RHI/RHIFwd.h>

namespace vex
{

using CleanupVariant = std::variant<std::unique_ptr<RHITexture>,
                                    std::unique_ptr<RHIBuffer>,
                                    std::unique_ptr<RHIAccelerationStructure>,
                                    std::unique_ptr<RHIObject>>;

void CleanupResource(CleanupVariant&& resource, RHIDescriptorPool& descriptorPool);

} // namespace vex