#pragma once

#include <Vex/Core/Types.h>

namespace vex
{

// Device settings only able to be set at device creation time.
struct DeviceCreationSettings
{
    // Enables the debug layer (meaning debug validation layers).
    bool enableGPUDebugLayer = false;
    // Enables GPU-based validation allowing for more thorough checks, with a potentially heavy performance cost.
    bool enableGPUBasedValidation = false;
    // Enables GPU resources having a name, useful while debugging to recognize a resource.
    bool enableNamedGPUResources = !VEX_SHIPPING;
    // Resources share large memory pages when enabled, otherwise each resource gets its own memory.
    bool useCustomResourceAllocator = true;
    // Byte size of the memory pages from which resources are allocated.
    u64 allocatorPageSize = 256ULL * 1024ULL * 1024ULL;
};

// Device settings that can be changed during runtime.
struct DeviceRuntimeSettings
{
    // GPU scoped events allow for knowing which workload the GPU was executing during profiling.
    // Has a very minor performance cost, so feel free to keep enabled when profiling.
    bool emitGPUScopedEvents = !VEX_SHIPPING;
};

struct DeviceSettings
{
    const DeviceCreationSettings creation;
    DeviceRuntimeSettings runtime;
};

} // namespace vex
