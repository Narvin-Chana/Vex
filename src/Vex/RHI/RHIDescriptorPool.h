#pragma once

#include <Vex/Core/Containers/FreeList.h>
#include <Vex/Core/Resource.h>
#include <Vex/Core/TextureSampler.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIObject.h>

namespace vex
{

enum class DescriptorType : u8
{
    Resource,
    Sampler,
};

class RHIDescriptorPool : public RHIObject
{
public:
    RHIDescriptorPool(const RHIDescriptorPool&) = delete;
    RHIDescriptorPool& operator=(const RHIDescriptorPool&) = delete;
    RHIDescriptorPool(RHIDescriptorPool&&) = delete;
    RHIDescriptorPool& operator=(RHIDescriptorPool&&) = delete;

    BindlessHandle AllocateStaticDescriptor(DescriptorType descriptorType);
    void FreeStaticDescriptor(DescriptorType descriptorType, BindlessHandle handle);

    bool IsValid(DescriptorType descriptorType, BindlessHandle handle) const;

#pragma region API-Specific
    BindlessHandle CreateBindlessSampler(const BindlessTextureSampler& textureSampler);
    void FreeBindlessSampler(BindlessHandle handle);

    // Nullifies the passed in descriptor handle slot, to indicate that the resource is no longer usable.
    // We don't use BindlessHandle, as it is technically no longer valid.
    void CopyNullDescriptor(DescriptorType descriptorType, u32 slotIndex);
#pragma endregion

protected:
    explicit RHIDescriptorPool(u32 size);

    struct BindlessAllocation
    {
        std::vector<u8> generations;
        FreeListAllocator32 handles;
    };
    BindlessAllocation allocator;
    BindlessAllocation samplerAllocator;
};

// Owns one resource slot of the descriptor pool.
class RHIBindlessDescriptor
{
public:
    explicit RHIBindlessDescriptor(RHIDescriptorPool& descriptorPool);
    ~RHIBindlessDescriptor();

    RHIBindlessDescriptor(const RHIBindlessDescriptor&) = delete;
    RHIBindlessDescriptor& operator=(const RHIBindlessDescriptor&) = delete;
    RHIBindlessDescriptor(RHIBindlessDescriptor&&) = delete;
    RHIBindlessDescriptor& operator=(RHIBindlessDescriptor&&) = delete;

    [[nodiscard]] BindlessHandle GetHandle() const
    {
        return handle;
    }

private:
    NonNullPtr<RHIDescriptorPool> descriptorPool;
    BindlessHandle handle;
};

} // namespace vex
