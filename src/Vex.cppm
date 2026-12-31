module;
#include <Vex.h>
#include <Vex/Core/ViewDesc.h>
export module Vex;

export namespace vex
{

using QueueTypes::Count;
using vex::AABB;
using vex::AccelerationStructure;
using vex::AccelerationStructureDesc;
using vex::Access;
using vex::AddressMode;
using vex::ASBuild;
using vex::ASGeometry;
using vex::ASGeometryType;
using vex::ASInstance;
using vex::ASType;
using vex::BindlessHandle;
using vex::BindlessTextureSampler;
using vex::BLASBuildDesc;
using vex::BLASGeometryDesc;
using vex::BlendFactor;
using vex::BlendOp;
using vex::BorderColor;
using vex::Buffer;
using vex::BufferBinding;
using vex::BufferBindingUsage;
using vex::BufferCopyDesc;
using vex::BufferDesc;
using vex::BufferReadbackContext;
using vex::BufferRegion;
using vex::BufferTextureCopyDesc;
using vex::BufferUsage;
using vex::BufferViewDesc;
using vex::ByteUtil;
using vex::ColorBlendState;
using vex::ColorSpace;
using vex::ColorWriteMask;
using vex::CommandContext;
using vex::CompareOp;
using vex::ConstantBinding;
using vex::CullMode;
using vex::DepthStencilBinding;
using vex::DepthStencilState;
using vex::DeviceRuntimeSettings;
using vex::DispatchMeshDesc;
using vex::DrawDesc;
using vex::RenderingDesc;
using vex::DynamicState;
using vex::FilterMode;
using vex::FormatUtil;
using vex::FrameBuffering;
using vex::FreeList;
using vex::GInvalidASHandle;
using vex::GInvalidBindlessHandle;
using vex::GInvalidBufferHandle;
using vex::GInvalidQueryHandle;
using vex::GInvalidTextureHandle;
using vex::GLogger;
using vex::GPUDeviceType;
using vex::Graphics;
using vex::GraphicsCreateDesc;
using vex::Handle;
using vex::Handle32;
using vex::Handle64;
using vex::HitGroup;
using vex::IndexBufferBinding;
using vex::IndexFormat;
using vex::InputAssembly;
using vex::InputTopology;
using vex::LoadOp;
using vex::LogicOp;
using vex::LogDestination;
using vex::Logger;
using vex::LogLevelToString;
using vex::MappedMemory;
using vex::NonNullPtr;
using vex::PhysicalDeviceInfo;
using vex::PlatformUtil;
using vex::PlatformWindow;
using vex::PlatformWindowHandle;
using vex::PolygonMode;
using vex::Query;
using vex::QueryHandle;
using vex::QueryStatus;
using vex::QueueType;
using vex::RasterizerState;
using vex::RayTracingShaderCollection;
using vex::RenderTargetBinding;
using vex::ResourceMemoryLocality;
using vex::ShaderModel;
using vex::ShaderType;
using vex::ShaderView;
using vex::Span;
using vex::StaticTextureSampler;
using vex::StencilOp;
using vex::StoreOp;
using vex::SwapChainDesc;
using vex::SyncToken;
using vex::Texture;
using vex::TextureAspect;
using vex::TextureBinding;
using vex::TextureBindingUsage;
using vex::TextureClearValue;
using vex::TextureCopyDesc;
using vex::TextureDesc;
using vex::TextureExtent3D;
using vex::TextureFormat;
using vex::TextureOffset3D;
using vex::TextureReadbackContext;
using vex::TextureRegion;
using vex::TextureSubresource;
using vex::TextureType;
using vex::TextureUsage;
using vex::TextureUtil;
using vex::TextureViewDesc;
using vex::TextureViewType;
using vex::TLASBuildDesc;
using vex::TLASInstance;
using vex::TLASInstanceDesc;
using vex::TraceRaysDesc;
using vex::UniqueAccelerationStructure;
using vex::UniqueBuffer;
using vex::UniqueTexture;
using vex::Winding;

// Have to export vex::operators in order for users to get syntaxic sugar to implicitly convert a BitEnum type to Flags.
// Eg: vex::TextureUsage::ShaderRead | vex::TextureUsage::ShaderReadWrite converts to vex::Flags<vex::TextureUsage>.
using vex::Flags;
using vex::operator|;
using vex::operator&;
using vex::operator^;
using vex::operator~;

using enum LogLevel;

// clang-format off
using vex::byte;
using vex::u8;
using vex::u16;
using vex::u32;
using vex::u64;
using vex::i8;
using vex::i16;
using vex::i32;
using vex::i64;
// clang-format on

#if VEX_SHADER_COMPILER
using sc::CompilationTarget;
using sc::HitGroupKey;
using sc::RayTracingShaderKey;
using sc::Shader;
using sc::ShaderCompiler;
using sc::ShaderCompilerBackend;
using sc::ShaderCompilerSettings;
using sc::ShaderDefine;
using sc::ShaderHotReloadErrorResponse;
using sc::ShaderHotReloadErrorsCallback;
using sc::ShaderKey;
using sc::ShaderReflection;
using sc::SpirvVersion;
#endif

} // namespace vex