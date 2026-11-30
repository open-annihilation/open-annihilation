// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "graphics_card.hpp"

#include "graphics_report.hpp"

#include "oa/platform/graphics_preference/user_gpu_preference.hpp"

#include <SDL3/SDL.h>

#include <iostream>
#include <optional>
#include <string>
#include <tuple>

namespace oa::app {
namespace {

namespace settings = oa::ui::engine_settings;
namespace preference = oa::platform::user_gpu_preference;

/// Returns the card a setting asks for, as SDL's preference for one.
///
/// @param card the setting
/// @return true for the least power, false for the fastest, empty for Automatic
std::optional<bool> low_power_of(settings::GraphicsCard card) noexcept {
    switch (card) {
    case settings::GraphicsCard::automatic:
        return std::nullopt;
    case settings::GraphicsCard::power_saving:
        return true;
    case settings::GraphicsCard::high_performance:
        return false;
    }
    return std::nullopt;
}

/// Returns Windows' choice for a setting.
///
/// @param card the setting
/// @return the choice
preference::Choice windows_choice(settings::GraphicsCard card) noexcept {
    switch (card) {
    case settings::GraphicsCard::automatic:
        return preference::Choice::system;
    case settings::GraphicsCard::power_saving:
        return preference::Choice::power_saving;
    case settings::GraphicsCard::high_performance:
        return preference::Choice::high_performance;
    }
    return preference::Choice::system;
}

/// Writes Windows' value for the executable, and logs what it did.
///
/// @param card the setting
void write_windows_choice(settings::GraphicsCard card) {
    std::string error;
    switch (preference::write_choice(windows_choice(card), error)) {
    case preference::Outcome::written:
        std::cout << graphics_log_prefix << "Windows starts the game on the "
                  << settings::graphics_card_text(card) << " graphics card from the next start\n";
        break;
    case preference::Outcome::removed:
        std::cout << graphics_log_prefix
                  << "Windows chooses the game's graphics card from the next start\n";
        break;
    case preference::Outcome::failed:
        std::cout << graphics_log_prefix
                  << "Windows' graphics card for the game was not set: " << error << '\n';
        break;
    case preference::Outcome::unchanged:
    case preference::Outcome::unsupported:
        break;
    }
}

} // namespace

void ask_for_graphics_card(settings::GraphicsCard card, bool players_own_profile) {
    const std::optional<bool> low_power = low_power_of(card);
    oa::platform::render_probe::set_device_power_preference(low_power);
    if (!low_power)
        return;
    std::cout << graphics_log_prefix << "the " << settings::graphics_card_text(card)
              << " graphics card is asked for\n";
    // At normal priority, so that the environment's variables still decide.
    // SDL's Metal renderer takes the built-in card unless told otherwise,
    // although its documentation says the default card, so Automatic sets
    // nothing to keep exactly what it did before the setting.
    const char* const value = *low_power ? "1" : "0";
#if defined(SDL_PLATFORM_MACOS)
    std::ignore = SDL_SetHint(SDL_HINT_RENDER_METAL_PREFER_LOW_POWER_DEVICE, value);
#endif
    std::ignore = SDL_SetHint(SDL_HINT_RENDER_GPU_LOW_POWER, value);
    if (players_own_profile)
        write_windows_choice(card);
}

void note_graphics_card_change(settings::GraphicsCard card, bool players_own_profile) {
    if (players_own_profile)
        write_windows_choice(card);
}

const oa::platform::render_probe::GraphicsCardList& machine_graphics_cards() {
    static const oa::platform::render_probe::GraphicsCardList cards =
        oa::platform::render_probe::list_graphics_cards();
    return cards;
}

} // namespace oa::app
