#pragma once

#include <array>

#include <Vex/Core/GraphicsPipeline.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{
struct DX12GPUContext;

namespace GraphicsPipeline
{

D3D12_COMPARISON_FUNC GetDX12ComparisonFuncFromCompareOp(CompareOp compareOp);
D3D12_STENCIL_OP GetDX12StencilOpFromStencilOp(StencilOp stencilOp);
D3D12_BLEND GetDX12BlendFromBlendFactor(NonNullPtr<DX12GPUContext> ctx, BlendFactor blendFactor);
D3D12_BLEND_OP GetDX12BlendOpFromBlendOp(BlendOp blendOp);
D3D12_LOGIC_OP GetDX12LogicOpFromLogicOp(LogicOp logicOp);
CD3DX12_RASTERIZER_DESC2 GetDX12RasterizerStateFromRasterizerState(const RasterizerState& rasterizerState);
CD3DX12_BLEND_DESC GetDX12BlendStateFromColorBlendState(NonNullPtr<DX12GPUContext> ctx,
                                                        const ColorBlendState& blendState);
CD3DX12_DEPTH_STENCIL_DESC2 GetDX12DepthStencilStateFromDepthStencilState(NonNullPtr<DX12GPUContext> ctx,
                                                                          const DepthStencilState& depthStencilState);
D3D12_PRIMITIVE_TOPOLOGY GetDX12PrimitiveTopologyFromInputAssembly(const InputAssembly& inputAssembly);
D3D12_PRIMITIVE_TOPOLOGY_TYPE GetDX12PrimitiveTopologyTypeFromInputAssembly(const InputAssembly& inputAssembly);
u32 GetNumRenderTargetsFromRenderTargetState(const RenderTargetState& renderTargetState);
std::array<DXGI_FORMAT, 8> GetRTVFormatsFromRenderTargetState(const RenderTargetState& renderTargetState);

} // namespace GraphicsPipeline

} // namespace vex::dx12