#include "RHIResourceLayout.h"

#include <Vex/Core/Logger.h>
#include <VexMacros.h>

namespace vex
{

void RHIResourceLayout::SetStaticSamplers(Span<const StaticTextureSampler> newSamplers,
                                          std::vector<std::unique_ptr<RHIObject>>& deferredReleases)
{
    VEX_CHECK(newSamplers.size() <= GMaxStaticSamplerCount,
              "Cannot set {} static samplers, the maximum is {}.",
              newSamplers.size(),
              GMaxStaticSamplerCount);

    Cleanup(deferredReleases);
    staticSamplers = { newSamplers.begin(), newSamplers.end() };
    Rebuild();
}

Span<const StaticTextureSampler> RHIResourceLayout::GetStaticSamplers() const
{
    return staticSamplers;
}

void RHIResourceLayout::Rebuild()
{
    Compile();
    ++version;
}

} // namespace vex
