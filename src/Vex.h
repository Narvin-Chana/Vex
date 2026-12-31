#pragma once

#include <Vex/Core/DrawHelpers.h>
#include <Vex/Core/GraphicsPipeline.h>
#include <Vex/Core/Logger.h>
#include <Vex/Core/RayTracing.h>
#include <Vex/Core/RenderingOps.h>
#include <Vex/Core/TextureSampler.h>
#include <Vex/Core/Utility/ByteUtils.h>
#include <Vex/Core/Utility/NonNullPtr.h>
#include <Vex/Core/ViewDesc.h>
#include <Vex/Framework/Bindings.h>
#include <Vex/Framework/CommandContext.h>
#include <Vex/Framework/Graphics.h>
#include <Vex/Framework/RenderingDesc.h>
#include <Vex/Framework/Utility/UniqueResource.h>
#include <VexMacros.h>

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