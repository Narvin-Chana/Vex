#pragma once

#include "RenderDoc.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <optional>
#include <span>

#include <gtest/gtest.h>

#if VEX_MODULES
#include <VexMacros.h>
import Vex;
import magic_enum;
#else
#include <Vex.h>
#endif

namespace vex
{

static const auto VexRootPath =
    std::filesystem::current_path().parent_path().parent_path().parent_path().parent_path().parent_path();
const std::filesystem::path TestShaderPath = VexRootPath / "tests/shaders";

// Tests are ran in Development, in Debug we should enable GPU validation to ease test development.

struct RenderDocInitializer
{
    RenderDocInitializer()
    {
        RenderDoc::Setup();
    }
};
inline RenderDocInitializer initializer{};

template <class ParamT>
struct VexTestParam : testing::TestWithParam<ParamT>
{
    Graphics graphics;
    ShaderCompiler shaderCompiler;
    VexTestParam()
        : graphics{ GraphicsCreateDesc{
              .useSwapChain = false,
              .enableGPUDebugLayer = VEX_DEBUG,
              .enableGPUBasedValidation = VEX_DEBUG,
          } }
        , shaderCompiler({ .shaderIncludeDirectories = { VexRootPath / "shaders" } })
    {
        GLogger.SetLogLevelFilter(Warning);
    }
};

struct VexTest : testing::Test
{
    Graphics graphics;
    ShaderCompiler shaderCompiler;

    VexTest()
        : graphics{ GraphicsCreateDesc{
              .useSwapChain = false,
              .enableGPUDebugLayer = VEX_DEBUG,
              .enableGPUBasedValidation = VEX_DEBUG,
          } }
        , shaderCompiler({ .shaderIncludeDirectories = { VexRootPath / "shaders" } })
    {
        GLogger.SetLogLevelFilter(Warning);
    }

protected:
    void SetUp() override
    {
        RenderDoc::StartCapture(testing::UnitTest::GetInstance()->current_test_info()->name());
    }

    void TearDown() override
    {
        RenderDoc::EndCapture();
    }
};

// Raytracing-specific version which will skip RT-tests if not supported on the current device.
struct RTVexTest : VexTest
{
protected:
    void SetUp() override
    {
        if (!graphics.IsRayTracingSupported())
        {
            GTEST_SKIP() << "Raytracing is not supported, skipping RT-related tests.";
        }
        VexTest::SetUp();
    }
};

const auto ShaderCompilerBackendValues = testing::Values(ShaderCompilerBackend::DXC, ShaderCompilerBackend::Slang);

inline std::string_view GetShaderExtension(ShaderCompilerBackend backend)
{
    switch (backend)
    {
    case ShaderCompilerBackend::DXC:
        return "hlsl";
    case ShaderCompilerBackend::Slang:
        return "slang";
    default:
        VEX_ASSERT(false);
    }
    std::unreachable();
}

struct VexPerShaderCompilerTest : VexTestParam<ShaderCompilerBackend>
{
    static ShaderCompilerBackend GetShaderCompilerBackend()
    {
        return GetParam();
    }
};

template <class T>
struct VexPerShaderCompilerTestParam : VexTestParam<std::tuple<ShaderCompilerBackend, T>>
{
    ShaderCompilerBackend GetShaderCompilerBackend()
    {
        return std::get<0>(VexTestParam<std::tuple<ShaderCompilerBackend, T>>::GetParam());
    }

    T GetParam()
    {
        return std::get<1>(VexTestParam<std::tuple<ShaderCompilerBackend, T>>::GetParam());
    }
};

#define INSTANTIATE_PER_SHADER_COMPILER_TEST_SUITE_P(name, type, values)                                               \
    INSTANTIATE_TEST_SUITE_P(name, type, testing::Combine(ShaderCompilerBackendValues, values));

struct VexPerQueueTest : VexTestParam<QueueType>
{
};

template <class T>
struct VexPerQueueTestWithParam : VexTestParam<std::tuple<QueueType, T>>
{
    QueueType GetQueueType()
    {
        return std::get<0>(VexTestParam<std::tuple<QueueType, T>>::GetParam());
    }

    T GetParam()
    {
        return std::get<1>(VexTestParam<std::tuple<QueueType, T>>::GetParam());
    }
};

const auto QueueTypeValue = testing::Values(QueueType::Graphics, QueueType::Compute, QueueType::Copy);

#define INSTANTIATE_PER_QUEUE_TEST_SUITE_P(name, type, values)                                                         \
    INSTANTIATE_TEST_SUITE_P(name, type, testing::Combine(QueueTypeValue, values));

template <class T>
bool ValidateTextureValue(const TextureReadbackContext& ctx, T expectedValue)
{
    std::vector<T> texels;
    texels.resize(ctx.GetDataByteSize() / sizeof(T));
    ctx.ReadData(std::as_writable_bytes(std::span{ texels }));
    return std::ranges::all_of(texels, [&](auto v) { return v == expectedValue; });
}

template <class T>
bool ValidateBufferValue(const BufferReadbackContext& ctx,
                         T expectedValue,
                         u64 firstElement = 0,
                         std::optional<u64> elementCount = std::nullopt)
{
    std::vector<T> bufferData;
    bufferData.resize(ctx.GetDataByteSize() / sizeof(T));
    ctx.ReadData(std::as_writable_bytes(std::span{ bufferData }));
    const auto elements = std::span{ bufferData }.subspan(firstElement, elementCount.value_or(std::dynamic_extent));
    return std::ranges::all_of(elements, [&](auto v) { return v == expectedValue; });
}

} // namespace vex
