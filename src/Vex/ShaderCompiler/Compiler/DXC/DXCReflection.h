#pragma once

#include <Vex/ShaderCompiler/Compiler/CompilerBase.h>

#if VEX_DX12
#include <Vex/ShaderCompiler/Compiler/DXC/DXCCompiler.h>
#endif

#if VEX_VULKAN
#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/Types.h>
#endif

namespace vex::sc
{
#if VEX_VULKAN
ShaderReflection GetSpirvReflection(Span<const byte> spvCode);
#endif

#if VEX_DX12
ShaderReflection GetDxcReflection(const ComPtr<IDxcResult>& compilationResult);
#endif

} // namespace vex::sc
