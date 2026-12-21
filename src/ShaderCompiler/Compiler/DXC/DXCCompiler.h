#pragma once

#include <vector>

// Include dependencies required by DXC.
#if defined(_WIN32)
// clang-format off
// unknwn.h must precede dxcapi.h.
#include <unknwn.h>
#include <dxcapi.h>
#include <windows.h>
#include <wrl/client.h>
// clang-format on

// MinGW ignores __declspec(uuid), so the IIDs used by IID_PPV_ARGS have to be declared by hand.
#if defined(__MINGW32__)
__CRT_UUID_DECL(IDxcBlob, 0x8BA5FB08, 0x5195, 0x40e2, 0xAC, 0x58, 0x0D, 0x98, 0x9C, 0x3A, 0x01, 0x02)
__CRT_UUID_DECL(IDxcBlobUtf8, 0x3DA636C9, 0xBA71, 0x4024, 0xA3, 0x01, 0x30, 0xCB, 0xF1, 0x25, 0x30, 0x5B)
__CRT_UUID_DECL(IDxcUtils, 0x4605C4CB, 0x2019, 0x492A, 0xAD, 0xA4, 0x65, 0xF2, 0x0B, 0xB7, 0xD6, 0x7F)
__CRT_UUID_DECL(IDxcResult, 0x58346CDA, 0xDDE7, 0x4497, 0x94, 0x61, 0x6F, 0x87, 0xAF, 0x5E, 0x06, 0x59)
__CRT_UUID_DECL(IDxcCompiler3, 0x228B4687, 0x5A6A, 0x4730, 0x90, 0x0C, 0x97, 0x02, 0xB2, 0x20, 0x3F, 0x54)
#endif

namespace vex::sc
{
template <class T>
using ComPtr = Microsoft::WRL::ComPtr<T>;
} // namespace vex::sc

#elif defined(__linux__)
#define __EMULATE_UUID 1
// DXC exposes an adapter for non-windows platforms.
#include <dxc/WinAdapter.h>
#include <dxc/dxcapi.h>

namespace vex::sc
{
template <class T>
using ComPtr = CComPtr<T>;
}
#endif

#include <ShaderCompiler/Compiler/CompilerBase.h>

namespace vex::sc
{
struct ShaderKey;
struct ShaderDefine;

struct DXCCompiler : public CompilerBase
{
    explicit DXCCompiler(std::vector<std::filesystem::path> includeDirectories = {});

    virtual std::expected<ShaderCompilationResult, std::string> CompileShader(
        const Shader& shader,
        const std::filesystem::path& filepath,
        const ShaderEnvironment& environment,
        const ShaderCompilerSettings& compilerSettings) override;
    virtual std::expected<ShaderCompilationResult, std::string> CompileShader(
        const Shader& shader,
        std::string_view sourceCode,
        const ShaderEnvironment& environment,
        const ShaderCompilerSettings& compilerSettings) override;

private:
    std::expected<SHA1HashDigest, std::string> GetShaderCodeHash(const Shader& shader,
                                                                 const DxcBuffer& shaderSource,
                                                                 const ShaderEnvironment& shaderEnv,
                                                                 const ShaderCompilerSettings& compilerSettings) const;
    std::expected<ShaderCompilationResult, std::string> CompileShaderFromBlob(
        const Shader& shader,
        const ComPtr<IDxcBlobEncoding>& shaderSourceBlob,
        const ShaderEnvironment& environment,
        const ShaderCompilerSettings& compilerSettings);
    std::expected<ComPtr<IDxcResult>, std::string> CompileShaderFromBuffer(
        const ShaderKey& key,
        const DxcBuffer& shaderSource,
        const std::vector<std::wstring>& args,
        const std::vector<std::pair<std::wstring, std::wstring>>& defines,
        const ShaderCompilerSettings& compilerSettings) const;

    ComPtr<IDxcCompiler3> compiler;
    ComPtr<IDxcUtils> utils;
    ComPtr<IDxcIncludeHandler> defaultIncludeHandler;
};

} // namespace vex::sc