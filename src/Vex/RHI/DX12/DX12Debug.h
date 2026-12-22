#pragma once

#include <string>

#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{
struct DX12GPUContext;

void InitializeDebugLayer(bool enableGPUDebugLayer, bool enableGPUBasedValidation);
void SetupDebugMessageCallback(const ComPtr<DX12Device>& device);
void CleanupDebugMessageCallback(const ComPtr<DX12Device>& device);

void SetDebugName(const DX12GPUContext& ctx, ID3D12Object* object, const std::string& name);

} // namespace vex::dx12