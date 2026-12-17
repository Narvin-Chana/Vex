#pragma once

#include <memory>

#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIImpl/RHIPhysicalDevice.h>

namespace vex
{

inline std::unique_ptr<RHIPhysicalDevice> GPhysicalDevice = nullptr;

} // namespace vex