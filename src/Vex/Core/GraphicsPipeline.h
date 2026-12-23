#pragma once

#include <array>

#include <Vex/Core/Containers/InlineVector.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/EnumFlags.h>
#include <Vex/Core/Utility/Hash.h>

#include <Vex/Core/Formats.h>

namespace vex
{

enum class IndexFormat : u8
{
    U16 = 16,
    U32 = 32,
};

enum class InputTopology : u8
{
    TriangleList,
    TriangleStrip,
    TriangleFan,
    LineList,
    LineStrip
};

struct InputAssembly
{
    InputTopology topology = InputTopology::TriangleList;
    bool primitiveRestartEnabled = false;

    constexpr bool operator==(const InputAssembly& other) const = default;
};

enum class CullMode : u8
{
    None,
    Front,
    Back,
};

enum class PolygonMode : u8
{
    Fill,
    Line,
};

enum class Winding : u8
{
    CounterClockwise,
    Clockwise,
};

struct RasterizerState
{
    bool depthClampEnabled = false;
    PolygonMode polygonMode = PolygonMode::Fill;
    CullMode cullMode = CullMode::Back;
    Winding winding = Winding::CounterClockwise;
    bool depthBiasEnabled = false;
    float depthBiasConstantFactor = 0;
    float depthBiasClamp = 0;
    float depthBiasSlopeFactor = 0;

    constexpr bool operator==(const RasterizerState& other) const = default;
};

// Note: for now Multisampling is unsupported in Vex. If the need ever arises it would be trivial to add.

// See this for an explanation of each operation:
// https://registry.khronos.org/vulkan/specs/latest/man/html/VkCompareOp.html#_description
// Mapping is 1:1 between DX12 and Vulkan (dx12 enum value is the vulkan enum value + 1).
enum class CompareOp : u8
{
    Never,
    Less,
    Equal,
    LessEqual,
    Greater,
    NotEqual,
    GreaterEqual,
    Always,
};

// See this for an explanation of each operation:
// https://registry.khronos.org/vulkan/specs/latest/man/html/VkStencilOp.html#_description
// Mapping is 1:1 between DX12 and Vulkan (dx12 enum value is the vulkan enum value + 1).
enum class StencilOp : u8
{
    Keep,
    Zero,
    Replace,
    IncrementClamp,
    DecrementClamp,
    Invert,
    IncrementWrap,
    DecrementWrap,
};

struct DepthStencilState
{
    bool depthTestEnabled = false;
    // Requires depthTestEnabled, otherwise depth is never written.
    bool depthWriteEnabled = false;
    CompareOp depthCompareOp = CompareOp::Always;
    bool depthBoundsTestEnabled = false;
    bool stencilTestEnabled = false;
    struct StencilOpState
    {
        StencilOp failOp = StencilOp::Keep;
        StencilOp passOp = StencilOp::Keep;
        StencilOp depthFailOp = StencilOp::Keep;
        CompareOp compareOp = CompareOp::Always;
        u8 readMask = 0xFF;
        u8 writeMask = 0xFF;

        constexpr bool operator==(const StencilOpState& other) const = default;
    };
    StencilOpState front;
    StencilOpState back;

    constexpr bool operator==(const DepthStencilState& other) const = default;
};

// See the following link for an explanation of each step:
// https://registry.khronos.org/vulkan/specs/latest/man/html/VkLogicOp.html#_description
enum class LogicOp : u8
{
    Clear,
    And,
    AndReverse,
    Copy,
    AndInverted,
    NoOp,
    Xor,
    Or,
    Nor,
    Equivalent,
    Invert,
    OrReverse,
    CopyInverted,
    OrInverted,
    Nand,
    Set,
};

// See the following link for more info:
// https://registry.khronos.org/vulkan/specs/latest/man/html/VkBlendFactor.html#_description
// This one has the same values in DX12 and Vulkan, but ordered differently...
enum class BlendFactor : u8
{
    Zero,
    One,
    SrcColor,
    OneMinusSrcColor,
    DstColor,
    OneMinusDstColor,
    SrcAlpha,
    OneMinusSrcAlpha,
    DstAlpha,
    OneMinusDstAlpha,
    ConstantColor,
    OneMinusConstantColor,
    ConstantAlpha,
    OneMinusConstantAlpha,
    SrcAlphaSaturate,
    Src1Color,
    OneMinusSrc1Color,
    Src1Alpha,
    OneMinusSrc1Alpha,
};

// See the following link for more info:
// https://registry.khronos.org/vulkan/specs/latest/man/html/VkBlendOp.html#_description
// The mapping is 1:1 here between DX12 and Vulkan (dx12 enum = vulkan enum + 1).
enum class BlendOp : u8
{
    Add,
    Subtract,
    ReverseSubtract,
    Min,
    Max,
};

// clang-format off

// Flags for which channels are written to the render target.
enum class ColorWriteMask : u8
{
    None    = 0,
    Red     = 1 << 0,
    Green   = 1 << 1,
    Blue    = 1 << 2,
    Alpha   = 1 << 3,
    All     = 0b1111,
};
VEX_ENUM_FLAG_BITS(ColorWriteMask);

// clang-format on

inline constexpr u32 GMaxSimultaneousRenderTargetCount = 8;

struct ColorBlendState
{
    bool logicOpEnabled = false;
    LogicOp logicOp = LogicOp::Clear;

    struct ColorBlendAttachment
    {
        bool blendEnabled = false;
        BlendFactor srcColorBlendFactor = BlendFactor::One;
        BlendFactor dstColorBlendFactor = BlendFactor::Zero;
        BlendOp colorBlendOp = BlendOp::Add;
        BlendFactor srcAlphaBlendFactor = BlendFactor::One;
        BlendFactor dstAlphaBlendFactor = BlendFactor::Zero;
        BlendOp alphaBlendOp = BlendOp::Add;
        Flags<ColorWriteMask> colorWriteMask = ColorWriteMask::All;

        constexpr bool operator==(const ColorBlendAttachment& other) const = default;
    };

    // One blend attachment per render target.
    InlineVector<ColorBlendAttachment, GMaxSimultaneousRenderTargetCount> attachments;

    constexpr bool operator==(const ColorBlendState& other) const = default;
};

struct RenderTargetState
{
    struct ColorFormat
    {
        TextureFormat format = TextureFormat::UNKNOWN;
        bool isSRGB = false;

        constexpr bool operator==(const ColorFormat& other) const = default;
    };
    InlineVector<ColorFormat, GMaxSimultaneousRenderTargetCount> colorFormats;
    TextureFormat depthStencilFormat = TextureFormat::UNKNOWN;

    constexpr bool operator==(const RenderTargetState& other) const = default;
};

// Contains state that is dynamic on all supported APIs and which can be changed without a PSO recompilation.
struct DynamicState
{
    // Color blend constants
    std::array<float, 4> blendConstants{ 1, 1, 1, 1 };

    u8 frontStencilReference = 0;
    u8 backStencilReference = 0;

    float minDepthBounds = 0;
    float maxDepthBounds = 1;

    constexpr bool operator==(const DynamicState& other) const = default;
};

} // namespace vex

// clang-format off

VEX_MAKE_HASHABLE(vex::InputAssembly,
    VEX_HASH_COMBINE(seed, obj.topology);
    VEX_HASH_COMBINE(seed, obj.primitiveRestartEnabled);
);

VEX_MAKE_HASHABLE(vex::RasterizerState,
    VEX_HASH_COMBINE(seed, obj.depthClampEnabled);
    VEX_HASH_COMBINE(seed, obj.polygonMode);
    VEX_HASH_COMBINE(seed, obj.cullMode);
    VEX_HASH_COMBINE(seed, obj.winding);
    VEX_HASH_COMBINE(seed, obj.depthBiasEnabled);
    VEX_HASH_COMBINE(seed, obj.depthBiasConstantFactor);
    VEX_HASH_COMBINE(seed, obj.depthBiasClamp);
    VEX_HASH_COMBINE(seed, obj.depthBiasSlopeFactor);
);

VEX_MAKE_HASHABLE(vex::DepthStencilState::StencilOpState,
    VEX_HASH_COMBINE(seed, obj.failOp);
    VEX_HASH_COMBINE(seed, obj.passOp);
    VEX_HASH_COMBINE(seed, obj.depthFailOp);
    VEX_HASH_COMBINE(seed, obj.compareOp);
    VEX_HASH_COMBINE(seed, obj.readMask);
    VEX_HASH_COMBINE(seed, obj.writeMask);
);

VEX_MAKE_HASHABLE(vex::DepthStencilState,
    VEX_HASH_COMBINE(seed, obj.depthTestEnabled);
    VEX_HASH_COMBINE(seed, obj.depthWriteEnabled);
    VEX_HASH_COMBINE(seed, obj.depthCompareOp);
    VEX_HASH_COMBINE(seed, obj.depthBoundsTestEnabled);
    VEX_HASH_COMBINE(seed, obj.stencilTestEnabled);
    VEX_HASH_COMBINE(seed, obj.front);
    VEX_HASH_COMBINE(seed, obj.back);
);

VEX_MAKE_HASHABLE(vex::ColorBlendState::ColorBlendAttachment,
    VEX_HASH_COMBINE(seed, obj.blendEnabled);
    VEX_HASH_COMBINE(seed, obj.srcColorBlendFactor);
    VEX_HASH_COMBINE(seed, obj.dstColorBlendFactor);
    VEX_HASH_COMBINE(seed, obj.colorBlendOp);
    VEX_HASH_COMBINE(seed, obj.srcAlphaBlendFactor);
    VEX_HASH_COMBINE(seed, obj.dstAlphaBlendFactor);
    VEX_HASH_COMBINE(seed, obj.alphaBlendOp);
    VEX_HASH_COMBINE(seed, obj.colorWriteMask);
);

VEX_MAKE_HASHABLE(vex::ColorBlendState,
    VEX_HASH_COMBINE(seed, obj.logicOpEnabled);
    VEX_HASH_COMBINE(seed, obj.logicOp);
    VEX_HASH_COMBINE_CONTAINER(seed, obj.attachments);
);

VEX_MAKE_HASHABLE(vex::RenderTargetState::ColorFormat,
    VEX_HASH_COMBINE(seed, obj.format);
    VEX_HASH_COMBINE(seed, obj.isSRGB);
);

VEX_MAKE_HASHABLE(vex::RenderTargetState,
    VEX_HASH_COMBINE_CONTAINER(seed, obj.colorFormats);
    VEX_HASH_COMBINE(seed, obj.depthStencilFormat);
);

VEX_MAKE_HASHABLE(vex::DynamicState,
    VEX_HASH_COMBINE_CONTAINER(seed, obj.blendConstants);
    VEX_HASH_COMBINE(seed, obj.frontStencilReference);
    VEX_HASH_COMBINE(seed, obj.backStencilReference);
    VEX_HASH_COMBINE(seed, obj.minDepthBounds);
    VEX_HASH_COMBINE(seed, obj.maxDepthBounds);
);

// clang-format on
