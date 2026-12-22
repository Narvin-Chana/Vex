#pragma once

#include <Vex/RHI/MemoryAllocation.h>
#include <Vex/RHI/RHIBarrier.h>
#include <Vex/RHI/RHIBindings.h>
#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIObject.h>
#include <Vex/RHI/Texture.h>

namespace vex
{

class RHITexture : public RHIObject
{
public:
    RHITexture(const RHITexture&) = delete;
    RHITexture& operator=(const RHITexture&) = delete;
    RHITexture(RHITexture&&) = delete;
    RHITexture& operator=(RHITexture&&) = delete;

    BindlessHandle GetOrCreateBindlessView(const TextureViewDesc& view, RHIDescriptorPool& descriptorPool);
    void FreeBindlessHandles(RHIDescriptorPool& descriptorPool);
    // TODO: free the allocation in the destructor instead, once ~Graphics no longer destroys the allocator before
    // the resources.
    void FreeAllocation();

    [[nodiscard]] const TextureDesc& GetDesc() const
    {
        return desc;
    }

    [[nodiscard]] const Allocation& GetAllocation() const
    {
        return allocation;
    }

protected:
    RHITexture() = default;
    explicit RHITexture(RHIAllocator& allocator)
        : allocator{ &allocator }
    {
    }

    TextureDesc desc{};
    RHIAllocator* allocator{};
    Allocation allocation;
};

struct RHITextureState
{
    BarrierSync sync = BarrierSync::None;
    BarrierAccess access = BarrierAccess::NoAccess;
    TextureLayout layout = TextureLayout::Undefined;

    constexpr bool operator==(const RHITextureState&) const = default;
};

} // namespace vex
