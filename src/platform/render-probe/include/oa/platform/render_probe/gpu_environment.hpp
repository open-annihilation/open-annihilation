// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The graphics card the drivers draw the window on, asked for through the
// process's environment, as Linux's drivers take it. The window's OpenGL
// renderer has no property to name a card, as SDL's GPU devices have
// (graphics_cards.hpp): Mesa's drivers read DRI_PRIME when they open their
// first screen, its Vulkan layer MESA_VK_DEVICE_SELECT as it lists devices,
// and NVIDIA's driver its offload variables when it starts, and a system
// with two cards gives every program the default one unless a variable
// says otherwise. What to set is decided here from the card list, so that
// it builds and is tested on every system; the app sets the variables and
// tests for NVIDIA's library through hooks.
#pragma once

#include "oa/platform/render_probe/graphics_cards.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::platform::render_probe {

/// The PCI vendor identifier of NVIDIA, whose proprietary driver and the
/// open one (NVK) both report it.
inline constexpr uint32_t nvidia_vendor_id = 0x10de;

/// The library of NVIDIA's own GLX driver. Naming it as the GLX vendor
/// where it is absent breaks OpenGL, so it is looked for first.
inline constexpr std::string_view nvidia_glx_library = "libGLX_nvidia.so.0";

/// One environment variable.
struct EnvironmentVariable {
    std::string name{};  ///< the variable's name
    std::string value{}; ///< the value it is given
};

/// What the process's environment and libraries answer and take.
struct EnvironmentHooks {
    void* context{};
    /// Says whether the process has a variable of the name, whatever its
    /// value; null means none is set.
    bool (*is_set)(void* context, std::string_view name){};
    /// Sets a variable, leaving one the process has; null sets nothing.
    void (*set)(void* context, std::string_view name, std::string_view value){};
    /// Says whether a library can be loaded; null means none can.
    bool (*can_load)(void* context, std::string_view library){};
};

/// What a choice of card asks of the environment.
struct GpuEnvironment {
    /// The card the choice names, its place in GraphicsCardList::names:
    /// the first discrete card for the fastest, the first integrated one
    /// for the least power. Empty where the choice names none.
    std::optional<std::size_t> card{};
    /// The variables to set, in the order they are set.
    std::vector<EnvironmentVariable> to_set{};
    /// The names of the variables the choice asks for that the process
    /// already has, which are left as they are.
    std::vector<std::string> kept{};
};

/// Names the card a choice asks for. Only a machine with two or more cards
/// that are not a virtual machine's has a choice to make.
///
/// @param low_power true for the card that uses the least power, false for
///     the fastest, empty for the system's own choice
/// @param cards the machine's cards
/// @return the first integrated card for the least power, the first
///     discrete card for the fastest; empty for the system's choice, a list
///     not read, fewer than two cards, or no card of the kind
[[nodiscard]] std::optional<std::size_t>
card_asked_for(std::optional<bool> low_power, const GraphicsCardList& cards) noexcept;

/// Works out what a choice of card asks of the environment on Linux. Two or
/// more cards that are not a virtual machine's must be listed, else it
/// asks nothing. The system's own choice asks nothing.
///
/// - The least power sets DRI_PRIME to 0, Mesa's default card.
/// - The fastest, where its card is NVIDIA's and the proprietary GLX
///   library can be loaded (nvidia_glx_library), sets
///   __NV_PRIME_RENDER_OFFLOAD to 1, __GLX_VENDOR_LIBRARY_NAME to nvidia
///   and __VK_LAYER_NV_optimus to NVIDIA_only.
/// - The fastest, for any other card, and for NVIDIA's under Mesa, sets
///   DRI_PRIME and MESA_VK_DEVICE_SELECT to the card's vendor and device
///   identifiers in lower-case hexadecimal, as 1002:73df.
///
/// A variable the process already has stays as it is, so that the player's
/// own launch settings decide.
///
/// @param low_power true for the card that uses the least power, false for
///     the fastest, empty for the system's own choice
/// @param cards the machine's cards, listed before any of these variables
///     is set: NVIDIA's layer then lists only its own
/// @param environment tells which variables are set and which library loads
/// @return the card, the variables to set and those left
[[nodiscard]] GpuEnvironment linux_gpu_environment(
    std::optional<bool> low_power,
    const GraphicsCardList& cards,
    const EnvironmentHooks& environment
);

/// Sets the variables a choice asks for, through the hooks.
///
/// @param asked what linux_gpu_environment worked out
/// @param environment takes the variables
void apply_gpu_environment(const GpuEnvironment& asked, const EnvironmentHooks& environment);

/// Finds the card an adapter name is, among a list's cards: the one whose
/// name shares the most words with it, in any letter case. A driver words a
/// card's name differently for each interface, OpenGL's with its renderer
/// and library after the card's name, Vulkan's with its driver's; the cards
/// of one maker share some words, so the card that shares most wins.
///
/// @param cards the machine's cards
/// @param adapter the name of the adapter a renderer or device draws on
/// @return the card's place in GraphicsCardList::names; empty where no card
///     shares a word with the name, or two share the most
[[nodiscard]] std::optional<std::size_t>
card_of_adapter(const GraphicsCardList& cards, std::string_view adapter);

} // namespace oa::platform::render_probe
