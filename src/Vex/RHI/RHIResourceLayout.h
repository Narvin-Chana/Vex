#pragma once

#include <memory>
#include <vector>

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/TextureSampler.h>
#include <Vex/Core/Types.h>

#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIObject.h>

namespace vex
{

class RHIResourceLayout : public RHIObject
{
public:
    RHIResourceLayout(const RHIResourceLayout&) = delete;
    RHIResourceLayout& operator=(const RHIResourceLayout&) = delete;
    RHIResourceLayout(RHIResourceLayout&&) = delete;
    RHIResourceLayout& operator=(RHIResourceLayout&&) = delete;

    void SetStaticSamplers(Span<const StaticTextureSampler> newSamplers,
                           std::vector<std::unique_ptr<RHIObject>>& deferredReleases);
    Span<const StaticTextureSampler> GetStaticSamplers() const;

    u32 version = 0;

protected:
    RHIResourceLayout() = default;

    void Rebuild();

    std::vector<StaticTextureSampler> staticSamplers;

private:
    void Cleanup(std::vector<std::unique_ptr<RHIObject>>& deferredReleases);
    void Compile();
};

} // namespace vex
