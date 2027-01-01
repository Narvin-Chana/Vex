#pragma once

#include <Vex/Core/Resource.h>
#include <Vex/Core/Texture.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHITexture.h>

#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{

struct DX12GPUContext;

// Uses the underlying resource's format if set to DXGI_FORMAT_UNKNOWN (and if the texture's format is not TYPELESS).
DXGI_FORMAT TextureViewToDXGIFormat(const TextureDesc& desc, const TextureViewDesc& view);

class DX12Texture final : public RHITexture
{
public:
    DX12Texture(NonNullPtr<DX12GPUContext> ctx, RHIAllocator& allocator, const TextureDesc& desc);
    // Takes ownership of the passed in texture.
    DX12Texture(NonNullPtr<DX12GPUContext> ctx, std::string name, ComPtr<ID3D12Resource> rawTex);

    ID3D12Resource* GetNativeTexture() const
    {
        return texture.Get();
    }

    NonNullPtr<DX12GPUContext> ctx;
    ComPtr<ID3D12Resource> texture;
};

} // namespace vex::dx12

template <>
struct vex::RHIImplType<vex::RHITexture>
{
    using Type = dx12::DX12Texture;
};
