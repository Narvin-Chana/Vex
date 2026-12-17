#pragma once

#include <memory>

#include <Vex/RHI/RHIImpl/RHIPhysicalDevice.h>
#include <Vex/RHI/RHIFwd.h>

namespace vex
{

inline std::unique_ptr<RHIPhysicalDevice> GPhysicalDevice = nullptr;

} // namespace vex