#include "RHIView.h"

#include <Vex/RHI/RHIDescriptorPool.h>

namespace vex
{

RHIView::~RHIView()
{
    if (descriptorPool)
    {
        descriptorPool->FreeStaticDescriptor(DescriptorType::Resource, bindlessHandle);
    }
}

void RHIView::AllocateBindlessHandle(RHIDescriptorPool& pool)
{
    descriptorPool = &pool;
    bindlessHandle = pool.AllocateStaticDescriptor(DescriptorType::Resource);
}

} // namespace vex
