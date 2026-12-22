#pragma once

#include <span>
#include <unordered_map>

#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/Buffer.h>
#include <Vex/RHI/MemoryAllocation.h>
#include <Vex/RHI/RHIBindings.h>
#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIObject.h>

namespace vex
{

class RHIBuffer : public RHIObject
{
public:
    RHIBuffer(const RHIBuffer&) = delete;
    RHIBuffer& operator=(const RHIBuffer&) = delete;
    RHIBuffer(RHIBuffer&&) = delete;
    RHIBuffer& operator=(RHIBuffer&&) = delete;

    [[nodiscard]] bool IsMappable() const;
    [[nodiscard]] Span<byte> GetMappedData() const;

    BindlessHandle GetOrCreateBindlessView(const BufferViewDesc& view, RHIDescriptorPool& descriptorPool);
    void FreeBindlessHandles(RHIDescriptorPool& descriptorPool);
    // TODO: free the allocation in the destructor instead, once ~Graphics no longer destroys the allocator before
    // the resources.
    void FreeAllocation();

    [[nodiscard]] const BufferDesc& GetDesc() const
    {
        return desc;
    }

    [[nodiscard]] const Allocation& GetAllocation() const
    {
        return allocation;
    }

protected:
    RHIBuffer(RHIAllocator& allocator, const BufferDesc& desc);

    BufferDesc desc;

    NonNullPtr<RHIAllocator> allocator;
    Allocation allocation;

    std::span<byte> mappedData;

private:
    void AllocateBindlessHandle(RHIDescriptorPool& descriptorPool, BindlessHandle handle, const BufferViewDesc& view);

    std::unordered_map<BufferViewDesc, BindlessHandle> viewCache;
};

} // namespace vex
