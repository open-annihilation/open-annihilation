// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The row's list of graphics cards made from what the system lists, and the
// graphics devices the game makes with the player's preference for a card.
// The systems' own lists are in graphics_cards_*.cpp and probe_apple.mm.
#include "oa/platform/render_probe/graphics_cards.hpp"

#include "oa/platform/render_probe.hpp"
#include "readers.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <tuple>

namespace oa::platform::render_probe {
namespace {

/// The preference set at start: unset, the least power, or the fastest.
enum class PowerPreference : uint8_t {
    unset,
    low_power,
    high_performance,
};

/// Set once at start, read wherever a device is made.
std::atomic<PowerPreference> power_preference{PowerPreference::unset};

} // namespace

GraphicsCardList card_list(std::span<const ListedCard> listed) {
    GraphicsCardList list;
    list.listed = true;
    std::vector<const ListedCard*> kept;
    for (const ListedCard& card : listed) {
        if (card.software_flag)
            continue;
        if (names_software_rasteriser(card.name, card.vendor_id, card.device_id) &&
            !names_virtual_adapter(card.name))
            continue;
        const bool repeated = std::any_of(kept.begin(), kept.end(), [&](const ListedCard* seen) {
            return seen->name == card.name && seen->vendor_id == card.vendor_id &&
                   seen->device_id == card.device_id;
        });
        if (repeated)
            continue;
        std::string name = clean_name(card.name);
        if (name.empty())
            continue;
        kept.push_back(&card);
        list.names.push_back(std::move(name));
        list.identities.push_back({card.vendor_id, card.device_id, card.kind});
    }
    return list;
}

GraphicsCardList list_graphics_cards() {
    std::vector<ListedCard> listed;
#if defined(_WIN32)
    const bool answered = readers::list_dxgi_cards(listed);
#elif defined(__APPLE__)
    const bool answered = readers::list_metal_cards(listed);
#elif defined(__linux__) && !defined(__ANDROID__)
    const bool answered = readers::list_vulkan_cards(listed);
#else
    const bool answered = false;
#endif
    return answered ? card_list(listed) : GraphicsCardList{};
}

void set_device_power_preference(std::optional<bool> low_power) noexcept {
    power_preference.store(
        !low_power   ? PowerPreference::unset
        : *low_power ? PowerPreference::low_power
                     : PowerPreference::high_performance
    );
}

std::optional<bool> device_power_preference() noexcept {
    switch (power_preference.load()) {
    case PowerPreference::unset:
        return std::nullopt;
    case PowerPreference::low_power:
        return true;
    case PowerPreference::high_performance:
        return false;
    }
    return std::nullopt;
}

namespace {

/// Makes the properties create_gpu_device makes a device with: what
/// SDL_CreateGPUDevice sets for the same arguments, the formats the stages
/// come as, no debug mode and no driver named, so that SDL picks the
/// interface or SDL_GPU_DRIVER names it, and the card preference where one
/// was set.
///
/// @param shader_formats the SDL_GPUShaderFormat bits the caller's stages come as
/// @return the properties, for the caller to destroy; 0 where none could be made
SDL_PropertiesID device_properties(uint32_t shader_formats) {
    const SDL_PropertiesID properties = SDL_CreateProperties();
    if (properties == 0)
        return 0;
    const auto format = [&](SDL_GPUShaderFormat bit, const char* property) {
        if ((shader_formats & bit) != 0)
            std::ignore = SDL_SetBooleanProperty(properties, property, true);
    };
    format(SDL_GPU_SHADERFORMAT_PRIVATE, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_PRIVATE_BOOLEAN);
    format(SDL_GPU_SHADERFORMAT_SPIRV, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN);
    format(SDL_GPU_SHADERFORMAT_DXBC, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXBC_BOOLEAN);
    format(SDL_GPU_SHADERFORMAT_DXIL, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXIL_BOOLEAN);
    format(SDL_GPU_SHADERFORMAT_MSL, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_MSL_BOOLEAN);
    format(SDL_GPU_SHADERFORMAT_METALLIB, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_METALLIB_BOOLEAN);
    std::ignore =
        SDL_SetBooleanProperty(properties, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, false);
    // Left out, SDL asks for the fastest card, as it always has.
    if (const std::optional<bool> low_power = device_power_preference())
        std::ignore = SDL_SetBooleanProperty(
            properties, SDL_PROP_GPU_DEVICE_CREATE_PREFERLOWPOWER_BOOLEAN, *low_power
        );
    return properties;
}

} // namespace

SDL_GPUDevice* create_gpu_device(uint32_t shader_formats) {
    const SDL_PropertiesID properties = device_properties(shader_formats);
    if (properties == 0)
        return nullptr;
    SDL_GPUDevice* const device = SDL_CreateGPUDeviceWithProperties(properties);
    SDL_DestroyProperties(properties);
    return device;
}

std::string gpu_device_interface(uint32_t shader_formats) {
    const SDL_PropertiesID properties = device_properties(shader_formats);
    if (properties == 0)
        return {};
    // SDL takes SDL_GPU_DRIVER's interface, or else the first of its
    // interfaces, in its own order, that can make a device with these
    // properties on this system; asking for each by name puts the same
    // question to each in turn, and makes no device.
    const char* const named = SDL_GetHint(SDL_HINT_GPU_DRIVER);
    std::string chosen;
    for (int index = 0; index < SDL_GetNumGPUDrivers(); ++index) {
        const char* const name = SDL_GetGPUDriver(index);
        if (name == nullptr || (named != nullptr && SDL_strcasecmp(named, name) != 0))
            continue;
        std::ignore =
            SDL_SetStringProperty(properties, SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING, name);
        if (SDL_GPUSupportsProperties(properties)) {
            chosen = name;
            break;
        }
        // A named interface that cannot make one is SDL's answer: none.
        if (named != nullptr)
            break;
    }
    SDL_DestroyProperties(properties);
    return chosen;
}

} // namespace oa::platform::render_probe
