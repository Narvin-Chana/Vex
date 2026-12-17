#pragma once

#include <memory>
#include <variant>

#include <Vex/Core/Utility/MaybeUninitialized.h>
#include <Vex/RHI/RHIImpl/RHIAccelerationStructure.h>
#include <Vex/RHI/RHIImpl/RHIBuffer.h>
#include <Vex/RHI/RHIImpl/RHIDeferredRelease.h>
#include <Vex/RHI/RHIImpl/RHITexture.h>

#include <Vex/RHI/RHIFwd.h>

namespace vex
{

using CleanupVariant = std::variant<std::unique_ptr<RHITexture>,
                                    std::unique_ptr<RHIBuffer>,
                                    // Required for internal RHI allocation cleanup.
                                    MaybeUninitialized<RHIBuffer>,
                                    std::unique_ptr<RHIAccelerationStructure>,
                                    RHIDeferredRelease>;

void CleanupResource(CleanupVariant&& resource, RHIDescriptorPool& descriptorPool, RHIAllocator& allocator);

} // namespace vex