// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The machine's graphics cards and which of them the game asks for: the
// cards the system lists, for the Graphics card setting's row, and the
// graphics devices the game makes on SDL's GPU interface, made with the
// player's preference for the card that uses the least power or the fastest
// one. Each system lists its cards through its own interface, looked up at
// run time as the adapter readers are (render_probe.hpp): DXGI on Windows,
// Metal on Apple systems, Vulkan on Linux.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

struct SDL_GPUDevice;

namespace oa::platform::render_probe {

/// What kind of adapter the system says a card is.
enum class CardKind : uint8_t {
    unknown,     ///< the system does not say
    integrated,  ///< built into the processor or the board, sharing the computer's memory
    discrete,    ///< a separate card with memory of its own
    virtual_gpu, ///< a virtual machine's adapter
};

/// A graphics adapter as the system lists it.
struct ListedCard {
    std::string name{};   ///< as its driver gives it
    uint32_t vendor_id{}; ///< its PCI vendor identifier; 0 for none
    uint32_t device_id{}; ///< its PCI device identifier; 0 for none
    bool software_flag{}; ///< the system marks it as drawing on the processor
    CardKind kind{};      ///< what the system says it is; Vulkan's device type
};

/// What the system said of a card besides its name.
struct CardIdentity {
    uint32_t vendor_id{}; ///< its PCI vendor identifier; 0 for none
    uint32_t device_id{}; ///< its PCI device identifier; 0 for none
    CardKind kind{};      ///< what the system says it is
};

/// The machine's graphics cards, as the Graphics card row shows them.
struct GraphicsCardList {
    /// The cards' names, cleaned (clean_name), in the order the system
    /// lists them: software rasterisers left out, a card listed twice by
    /// name and identifiers named once.
    std::vector<std::string> names{};
    /// The system was asked and answered. False where this build cannot ask
    /// it, or the interface is missing (Windows before Vista, Linux without
    /// Vulkan): the row then offers the choice without naming a card.
    bool listed{};
    /// What the system said of each card in names, in the same order.
    std::vector<CardIdentity> identities{};

    /// Whether the machine has one graphics card, so there is nothing to
    /// choose: the row shows its name and locks.
    ///
    /// @return true when the list was read and holds exactly one card
    [[nodiscard]] bool single() const noexcept { return listed && names.size() == 1; }
};

/// Makes the row's list from what the system listed: leaves out an adapter
/// the system marks as drawing on the processor, and every software
/// rasteriser (names_software_rasteriser) that is not a virtual machine's
/// adapter, which is the only card a virtual machine has; cleans the names;
/// and names a card listed twice, by the same name and identifiers, once.
/// Each card kept brings its identifiers and kind (GraphicsCardList::identities).
///
/// @param listed the adapters, in the system's order
/// @return the list, read (GraphicsCardList::listed)
[[nodiscard]] GraphicsCardList card_list(std::span<const ListedCard> listed);

/// Asks the system for its graphics cards: DXGI's adapters on Windows from
/// Vista, Metal's devices on macOS (the one device on iOS), Vulkan's
/// physical devices on Linux, through a Vulkan library SDL loads. It may
/// take a moment on Linux, where Vulkan makes an instance to list them, so
/// a caller asks once.
///
/// @return the cards; not listed where the system cannot say
[[nodiscard]] GraphicsCardList list_graphics_cards();

/// Sets the card the graphics devices the game makes ask SDL for, for the
/// rest of the run: true for the card that uses the least power, false for
/// the fastest, empty for SDL's own choice, which is the fastest. Set it
/// once at start, before any device is made.
///
/// @param low_power the preference
void set_device_power_preference(std::optional<bool> low_power) noexcept;

/// Returns the card the graphics devices ask for (set_device_power_preference).
///
/// @return true for the least power, false for the fastest, empty for SDL's choice
[[nodiscard]] std::optional<bool> device_power_preference() noexcept;

/// Makes a graphics device on SDL's GPU interface, as SDL_CreateGPUDevice
/// makes one with no debug mode and no named driver, asking for the card of
/// device_power_preference where one was set; SDL_GPU_DRIVER still names
/// the interface.
///
/// @param shader_formats the SDL_GPUShaderFormat bits the caller's stages come as
/// @return the device; null with SDL's error set where none could be made
[[nodiscard]] SDL_GPUDevice* create_gpu_device(uint32_t shader_formats);

/// Names the interface create_gpu_device would make a device on, without
/// making one: SDL_GPU_DRIVER's where it names one that can make it, else the
/// first of SDL's interfaces, in SDL's order, that can make one for the
/// shader formats and the card preference on this system, as SDL picks. SDL
/// readies each interface it asks, as it does before making a device: on
/// Vulkan that loads the library and makes an instance, so a caller asks
/// once. The video subsystem must be up.
///
/// @param shader_formats the SDL_GPUShaderFormat bits the caller's stages come as
/// @return SDL's name for the interface, such as vulkan or metal; empty
///     where SDL would make the device on none
[[nodiscard]] std::string gpu_device_interface(uint32_t shader_formats);

} // namespace oa::platform::render_probe
