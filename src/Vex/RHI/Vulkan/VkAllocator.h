#pragma once

#include <unordered_map>

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIAllocator.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex
{
enum class ResourceMemoryLocality : u8;
}

namespace vex::vk
{
struct VkGPUContext;

namespace AllocatorUtils
{

::vk::MemoryPropertyFlags GetMemoryPropsFromLocality(ResourceMemoryLocality locality);
u32 GetBestSuitedMemoryTypeIndex(::vk::PhysicalDevice device, u32 typeFilter, ::vk::MemoryPropertyFlags flags);
bool IsMemoryTypeIndexMappable(::vk::PhysicalDevice device, u32 memoryTypeIndex);

} // namespace AllocatorUtils

class VkAllocator final : public RHIAllocatorBase
{
public:
    VkAllocator(NonNullPtr<VkGPUContext> ctx);
    ~VkAllocator();

    std::pair<::vk::DeviceMemory, Allocation> AllocateResource(ResourceMemoryLocality memLocality,
                                                               const ::vk::MemoryRequirements& memReq);
    void FreeResource(const Allocation& alloc);

    ::vk::DeviceMemory GetMemoryFromAllocation(const Allocation& allocation);
    Span<byte> GetMappedDataFromAllocation(const Allocation& allocation);

protected:
    virtual void OnPageAllocated(PageHandle handle, u32 memoryTypeIndex) override;
    virtual void OnPageFreed(PageHandle handle, u32 memoryTypeIndex) override;

    // Not using UniqueDeviceMemory here because of weird quirk with maps in vectors.
    // Contains a pair of the memory with its (potentially empty) mapped memory.
    std::vector<std::unordered_map<PageHandle, std::pair<::vk::DeviceMemory, Span<byte>>>> memoryPagesByType;

    NonNullPtr<VkGPUContext> ctx;
};

} // namespace vex::vk