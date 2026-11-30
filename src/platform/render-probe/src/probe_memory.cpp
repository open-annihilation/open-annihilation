// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How much of an adapter's memory the game uses and may use: the renderer's
// and a graphics device's, each through the reader of its graphics
// interface where this system has one, and a Vulkan memory budget summed
// over the device-local heaps.
#include "oa/platform/render_probe.hpp"

#include "readers.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

namespace oa::platform::render_probe {
namespace {

/// The flag of a Vulkan memory heap on the device's own memory
/// (VK_MEMORY_HEAP_DEVICE_LOCAL_BIT).
constexpr uint32_t kDeviceLocalHeap = 1;

#if defined(_WIN32)
/// SDL's name for its Direct3D 11 renderer.
constexpr std::string_view kDirect3d11Renderer = "direct3d11";
/// SDL's name for its Direct3D 12 renderer, and for its graphics device's
/// Direct3D 12 driver.
constexpr std::string_view kDirect3d12Renderer = "direct3d12";
#endif
#if defined(__APPLE__)
/// SDL's name for its Metal renderer and its graphics device's Metal driver.
constexpr std::string_view kMetalDriver = "metal";
#endif

/// Returns a text SDL gave, or an empty one for none.
///
/// @param text the text; may be null
/// @return the text
std::string_view sdl_text(const char* text) noexcept {
    return text != nullptr ? std::string_view(text) : std::string_view();
}

} // namespace

VideoMemory sum_device_local_heaps(
    std::span<const uint32_t> heap_flags,
    std::span<const uint64_t> usage,
    std::span<const uint64_t> budget
) noexcept {
    const std::size_t heaps = std::min({heap_flags.size(), usage.size(), budget.size()});
    VideoMemory memory{};
    for (std::size_t heap = 0; heap < heaps; ++heap) {
        if ((heap_flags[heap] & kDeviceLocalHeap) == 0)
            continue;
        memory.used += usage[heap];
        memory.available += budget[heap];
    }
    // A driver that names the extension gives every heap a budget; none
    // means the figures are not real.
    if (memory.available == 0)
        return {};
    memory.read = true;
    return memory;
}

VideoMemory renderer_video_memory(SDL_Renderer* renderer) {
    if (renderer == nullptr)
        return {};
    [[maybe_unused]] const std::string_view name = sdl_text(SDL_GetRendererName(renderer));
#if defined(_WIN32)
    if (name == kDirect3d11Renderer || name == kDirect3d12Renderer)
        return readers::read_direct3d_memory(renderer, name);
#endif
#if defined(__APPLE__)
    if (name == kMetalDriver)
        return readers::read_metal_memory(renderer);
#endif
#if defined(_WIN32) || defined(__linux__)
    if (name == vulkan_renderer)
        return readers::read_vulkan_memory(renderer);
#endif
#if SDL_VERSION_ATLEAST(3, 4, 0)
    if (name == gpu_renderer)
        return gpu_device_video_memory(SDL_GetGPURendererDevice(renderer));
#endif
    return {};
}

VideoMemory gpu_device_video_memory(SDL_GPUDevice* device) {
    if (device == nullptr)
        return {};
    [[maybe_unused]] const std::string_view driver = sdl_text(SDL_GetGPUDeviceDriver(device));
    [[maybe_unused]] const std::string adapter = gpu_device_adapter(device);
#if defined(__APPLE__)
    if (driver == kMetalDriver)
        return readers::read_metal_memory_by_name(adapter);
#endif
#if defined(_WIN32) || defined(__linux__)
    if (driver == vulkan_renderer)
        return readers::read_vulkan_memory_by_name(adapter);
#endif
#if defined(_WIN32)
    if (driver == kDirect3d12Renderer)
        return readers::read_dxgi_memory_by_name(adapter);
#endif
    return {};
}

} // namespace oa::platform::render_probe
