#pragma once

#include <Vex/Core/GraphicsPipeline.h>
#include <Vex/Core/ShaderView.h>

namespace vex
{

struct DrawDesc
{
    ShaderView vertexShader;
    // If not provided the pixel pass is omitted. Could be used for a depth only pass
    std::optional<ShaderView> pixelShader;
    InputAssembly inputAssembly;
    RasterizerState rasterizerState;
    DepthStencilState depthStencilState;
    ColorBlendState colorBlendState;
    DynamicState dynamicState;
};

struct DispatchMeshDesc
{
    std::optional<ShaderView> amplificationShader;
    ShaderView meshShader;
    // If not provided the pixel pass is omitted. Could be used for a depth only pass
    std::optional<ShaderView> pixelShader;
    InputAssembly inputAssembly;
    RasterizerState rasterizerState;
    DepthStencilState depthStencilState;
    ColorBlendState colorBlendState;
    DynamicState dynamicState;
};

} // namespace vex