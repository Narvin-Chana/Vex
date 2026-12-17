#pragma once

#include <Vex/Core/DrawHelpers.h>
#include <Vex/Core/GraphicsPipeline.h>
#include <Vex/Core/Logger.h>
#include <Vex/Core/RayTracing.h>
#include <Vex/Core/TextureSampler.h>
#include <Vex/Core/Utility/ByteUtils.h>
#include <Vex/Core/Utility/NonNullPtr.h>
#include <Vex/Framework/CommandContext.h>
#include <Vex/Framework/Graphics.h>
#include <Vex/Framework/Utility/UniqueResource.h>
#include <VexMacros.h>

#include <Vex/RHI/Bindings.h>
#include <Vex/RHI/RHIImpl/RHIAccelerationStructure.h>
#include <Vex/RHI/RHIImpl/RHIBuffer.h>
#include <Vex/RHI/RHIImpl/RHITexture.h>

#if VEX_SHADER_COMPILER
#include <Vex/ShaderCompiler/RayTracingShaderKey.h>
#include <Vex/ShaderCompiler/Shader.h>
#include <Vex/ShaderCompiler/ShaderCompiler.h>
#include <Vex/ShaderCompiler/ShaderKey.h>
namespace vex
{
using namespace sc;
} // namespace vex
#endif