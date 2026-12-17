#pragma once

#include <Vex/Core/Platform/Debug.h>
#include <Vex/Core/Platform/PlatformWindow.h>

#if defined(_WIN32)
#include <Vex/Core/Platform/Windows/HResult.h>
#elif defined(__linux__)
// Nothing for now...
#endif
