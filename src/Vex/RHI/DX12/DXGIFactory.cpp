// Required for CLSID_D3D12AsyncCommandsFallback, which is not contained in dxguid.lib.
#define INITGUID

#include "DXGIFactory.h"

#include <Vex/Core/Utility/WString.h>

#include <Vex/Core/Platform/Windows/HRChecker.h>

namespace vex::dx12
{

ComPtr<IDXGIFactory7> DXGIFactory::dxgiFactory;

void DXGIFactory::InitializeDXGIFactory()
{
    if (dxgiFactory && dxgiFactory->IsCurrent())
        return;

    chk << CreateDXGIFactory2(0, IID_PPV_ARGS(&dxgiFactory));
}

void DXGIFactory::EnableAsyncCommandsFallback()
{
    ComPtr<ID3D12AsyncCommandsFallback> fallback;
    if (SUCCEEDED(D3D12GetInterface(CLSID_D3D12AsyncCommandsFallback, IID_PPV_ARGS(&fallback))))
    {
        chk << fallback->SetFallbackLayerEnabled(TRUE);
    }
}

ComPtr<DX12Device> DXGIFactory::CreateDeviceStrict(IDXGIAdapter* adapter, D3D_FEATURE_LEVEL minimumFeatureLevel)
{
    ComPtr<DX12Device> device;
    chk << D3D12CreateDevice(adapter, minimumFeatureLevel, IID_PPV_ARGS(&device));
    return device;
}

std::string DXGIFactory::GetDeviceAdapterName(const ComPtr<ID3D12Device>& device)
{
    if (!device)
    {
        return "Unknown Adapter";
    }

    // First, we need to get the LUID (Locally Unique Identifier) of the adapter
    LUID adapterLuid = device->GetAdapterLuid();

    // Enumerate adapters to find the one matching our LUID
    ComPtr<IDXGIAdapter1> adapter;
    for (UINT i = 0; dxgiFactory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i)
    {
        DXGI_ADAPTER_DESC1 adapterDesc;
        chk << adapter->GetDesc1(&adapterDesc);

        // Compare LUIDs
        if (adapterDesc.AdapterLuid.LowPart == adapterLuid.LowPart &&
            adapterDesc.AdapterLuid.HighPart == adapterLuid.HighPart)
        {
            return PlatformUtil::WStringToString(adapterDesc.Description);
        }
    }

    return "Adapter Not Found";
}

ComPtr<IDXGISwapChain4> DXGIFactory::CreateSwapChain(const DXGI_SWAP_CHAIN_DESC1& desc,
                                                     const ComPtr<ID3D12CommandQueue>& commandQueue,
                                                     HWND hwnd)
{
    ComPtr<IDXGISwapChain4> swapChain;
    chk << dxgiFactory->CreateSwapChainForHwnd(commandQueue.Get(),
                                               hwnd,
                                               &desc,
                                               nullptr,
                                               nullptr,
                                               reinterpret_cast<IDXGISwapChain1**>(swapChain.GetAddressOf()));
    // Disable native alt+enter fullscreen toggle.
    chk << dxgiFactory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
    return swapChain;
}

} // namespace vex::dx12
