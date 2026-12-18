#pragma once

#include <Vex/Core/Containers/InlineVector.h>
#include <Vex/Core/GraphicsPipeline.h>
#include <Vex/Core/Logger.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIFwd.h>

namespace vex
{

// Range of a buffer read directly by the GPU (vertex, index and acceleration structure inputs), no view is needed.
struct RHIBufferRange
{
    NonNullPtr<RHIBuffer> buffer;
    u64 byteOffset = 0;
    u64 byteSize = 0;
    u32 strideByteSize = 0;

    [[nodiscard]] u32 GetElementCount() const
    {
        VEX_ASSERT(strideByteSize != 0);
        return static_cast<u32>(byteSize / strideByteSize);
    }
};

struct RHIDrawResources
{
    InlineVector<NonNullPtr<RHITextureView>, GMaxSimultaneousRenderTargetCount> renderTargets;
    RHITextureView* depthStencil = nullptr;
};

} // namespace vex
