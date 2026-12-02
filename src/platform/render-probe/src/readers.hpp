// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The adapter readers describe calls, one for each graphics interface. Each
// exists only on the systems whose sources define it (CMakeLists.txt): a
// caller names one only under the same #if as its definition.
#pragma once

#include "oa/platform/render_probe/graphics_cards.hpp"
#include "oa/platform/render_probe.hpp"

#include <string_view>
#include <vector>

namespace oa::platform::render_probe::readers {

#if defined(_WIN32)
/// Reads the adapter behind a Direct3D renderer: a Direct3D 9 device's
/// adapter identifier, or a Direct3D 11 or 12 device's DXGI adapter
/// description with its software flag.
///
/// @param renderer the renderer
/// @param[in,out] facts the facts; renderer names the driver, and the
///     adapter's name, vendor, identifiers and flag are filled where read
/// @return true when the adapter was read
bool read_direct3d_adapter(SDL_Renderer* renderer, AdapterFacts& facts);

/// Asks SDL's Direct3D 9 device whether it can draw (TestCooperativeLevel).
///
/// @param renderer the renderer, SDL's Direct3D 9 renderer
/// @return the device's state; unknown when SDL gives no device
DeviceState direct3d9_device_state(SDL_Renderer* renderer) noexcept;

/// Says whether the game runs under Wine, which provides Windows'
/// interfaces on another system: ntdll.dll then exports wine_get_version.
///
/// @return true under Wine
bool running_under_wine();

/// Reads the local video memory of the DXGI adapter behind SDL's Direct3D
/// 11 or 12 renderer (IDXGIAdapter3::QueryVideoMemoryInfo): this process's
/// usage and its budget. Direct3D 9, and a system before the interface,
/// read nothing.
///
/// @param renderer the renderer
/// @param name SDL's name for the render driver
/// @return the figures; read is false where none were given
VideoMemory read_direct3d_memory(SDL_Renderer* renderer, std::string_view name);

/// Reads the local video memory of the DXGI adapter of a name, as
/// read_direct3d_memory does: the adapter of that name among a DXGI
/// factory's, or the only hardware one there is. dxgi.dll is looked up among
/// the libraries the process has loaded, never loaded or linked here.
///
/// @param adapter the adapter's name, cleaned (clean_name); empty matches
///     only an only adapter
/// @return the figures; read is false where none were given
VideoMemory read_dxgi_memory_by_name(std::string_view adapter);

/// Lists DXGI's adapters, from Vista: their names, identifiers and software
/// flag, through a factory of dxgi.dll looked up at run time.
///
/// @param[out] listed the adapters, in DXGI's order
/// @return false where DXGI is missing or cannot list them
bool list_dxgi_cards(std::vector<ListedCard>& listed);
#endif

#if defined(__APPLE__)
/// Reads the name of the Metal device behind SDL's Metal renderer.
///
/// @param renderer the renderer
/// @param[in,out] facts the facts; the adapter's name is filled where read
/// @return true when the device was named
bool read_metal_adapter(SDL_Renderer* renderer, AdapterFacts& facts);

/// Reads the Metal device behind SDL's Metal renderer: the bytes it has
/// allocated (currentAllocatedSize), its recommended working set
/// (recommendedMaxWorkingSetSize) and whether it shares the system's memory
/// (hasUnifiedMemory).
///
/// @param renderer the renderer
/// @return the figures; read is false where none were given
VideoMemory read_metal_memory(SDL_Renderer* renderer);

/// Reads a Metal device as read_metal_memory does: the one of a name among
/// the system's Metal devices, or the only one there is.
///
/// @param adapter the device's name, cleaned (clean_name); empty matches
///     only an only device
/// @return the figures; read is false where none were given
VideoMemory read_metal_memory_by_name(std::string_view adapter);

/// Lists Metal's devices: every one on macOS (MTLCopyAllDevices), the one
/// device elsewhere, through the functions of the Metal library SDL brings in.
///
/// @param[out] listed the devices, by name
/// @return false where Metal gives none
bool list_metal_cards(std::vector<ListedCard>& listed);
#endif

#if defined(_WIN32) || defined(__linux__)
/// Reads the Vulkan physical device behind SDL's Vulkan renderer: its name,
/// identifiers, whether it is of CPU type, and its largest 2D image side.
///
/// @param renderer the renderer
/// @param[in,out] facts the facts; the adapter's name, identifiers,
///     software flag and device texture limit are filled where read
/// @return true when the device was read
bool read_vulkan_adapter(SDL_Renderer* renderer, AdapterFacts& facts);

/// Reads the memory budget (VK_EXT_memory_budget) of the Vulkan physical
/// device behind SDL's Vulkan renderer over its device-local heaps
/// (sum_device_local_heaps). The query goes through a Vulkan 1.1 instance the
/// probe makes once and keeps, on the physical device of the same name and
/// identifiers, since the usage it gives is the whole process's.
///
/// @param renderer the renderer
/// @return the figures; read is false where none were given
VideoMemory read_vulkan_memory(SDL_Renderer* renderer);

/// Reads a Vulkan physical device's memory budget as read_vulkan_memory
/// does: the one of a name among the probe's instance's, or the only one
/// there is.
///
/// @param adapter the device's name, cleaned (clean_name); empty matches
///     only an only device
/// @return the figures; read is false where none were given
VideoMemory read_vulkan_memory_by_name(std::string_view adapter);

/// Lists Vulkan's physical devices through an instance of its own, made with
/// the Vulkan library SDL loads and destroyed before it returns.
///
/// @param[out] listed the devices: names, identifiers, the CPU type as the
///     software flag, and the kind Vulkan's device type names
/// @return false where there is no Vulkan library or instance
bool list_vulkan_cards(std::vector<ListedCard>& listed);
#endif

/// Reads the OpenGL renderer and vendor strings while SDL's context is
/// current; never when no context is current.
///
/// @param[in,out] facts the facts; the adapter's name and vendor are filled
///     where read
/// @return true when the renderer string was read
bool read_gl_adapter(AdapterFacts& facts);

/// Reads the name of SDL's graphics device behind SDL's gpu renderer; on an
/// SDL before 3.4, which cannot name it, reads nothing.
///
/// @param renderer the renderer
/// @param[in,out] facts the facts; the adapter's name is filled where read
/// @return true when the device was named
bool read_gpu_adapter(SDL_Renderer* renderer, AdapterFacts& facts);

} // namespace oa::platform::render_probe::readers
