#pragma once

#include <Vex/Core/MemoryAllocation.h>
#include <Vex/Core/Texture.h>
#include <Vex/Core/ViewDesc.h>

#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIObject.h>

namespace vex
{

class RHITexture : public RHIObject
{
public:
    ~RHITexture() override;
    RHITexture(const RHITexture&) = delete;
    RHITexture& operator=(const RHITexture&) = delete;
    RHITexture(RHITexture&&) = delete;
    RHITexture& operator=(RHITexture&&) = delete;

    BindlessHandle GetOrCreateBindlessView(const TextureViewDesc& view, RHIDescriptorPool& descriptorPool);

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
    RHIDescriptorPool* bindlessPool{};
};

} // namespace vex
