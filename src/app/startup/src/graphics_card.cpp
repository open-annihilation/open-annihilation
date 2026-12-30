// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/startup/graphics_card.hpp"

#include "oa/app/shell/graphics_report.hpp"

#include "oa/platform/graphics_preference/user_gpu_preference.hpp"
#include "oa/platform/render_probe/gpu_environment.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace oa::app {
namespace {

namespace settings = oa::ui::engine_settings;
namespace preference = oa::platform::user_gpu_preference;
namespace render_probe = oa::platform::render_probe;

/// The card this start asked a Linux system's drivers for, its place in the
/// machine's list (ask_for_graphics_card). Empty where none was asked: on
/// another system, for Automatic, with fewer than two cards listed, or with
/// no card of the kind asked for.
std::optional<std::size_t> card_asked_of_drivers{};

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

#if defined(__linux__) && !defined(__ANDROID__)

/// Says whether the process has an environment variable.
///
/// @param name the variable's name
/// @return true when it is set, to any value
bool process_has_variable(void*, std::string_view name) {
    return std::getenv(std::string(name).c_str()) != nullptr;
}

/// Sets an environment variable of the process, leaving one it has.
///
/// @param name the variable's name
/// @param value the value
void set_process_variable(void*, std::string_view name, std::string_view value) {
    std::ignore = ::setenv(std::string(name).c_str(), std::string(value).c_str(), 0);
}

/// Says whether a library can be loaded, which it leaves unloaded again.
///
/// @param library the library's file name
/// @return true when the system loads it
bool process_can_load(void*, std::string_view library) {
    SDL_SharedObject* const loaded = SDL_LoadObject(std::string(library).c_str());
    if (loaded == nullptr)
        return false;
    SDL_UnloadObject(loaded);
    return true;
}

/// Writes the variables set as "NAME=value", as the start's log gives them.
///
/// @param asked what the choice asked of the environment
/// @return the variables joined with commas; empty where none is set
std::string environment_words(const render_probe::GpuEnvironment& asked) {
    std::string words;
    for (const render_probe::EnvironmentVariable& variable : asked.to_set) {
        if (!words.empty())
            words += ", ";
        words += variable.name + '=' + variable.value;
    }
    return words;
}

/// Writes the names of the variables the environment already had, as the
/// start's log gives them.
///
/// @param names the names
/// @return the names joined with commas
std::string names_words(const std::vector<std::string>& names) {
    std::string words;
    for (const std::string& name : names) {
        if (!words.empty())
            words += ", ";
        words += name;
    }
    return words;
}

/// Asks the window's drivers for the card the setting chooses, through the
/// environment, and logs what it did. The machine's cards are listed first:
/// the NVIDIA driver's Vulkan layer lists only its own card once its
/// variable is set, and the list names the cards the row offers. Nothing
/// has opened a graphics driver for the window by now (the video driver is
/// up, which loads none), so the drivers read the variables as they start.
///
/// @param low_power true for the card that uses the least power, false for
///     the fastest
void ask_window_drivers_for_card(bool low_power) {
    const render_probe::GraphicsCardList& cards = machine_graphics_cards();
    const render_probe::EnvironmentHooks hooks{
        nullptr, &process_has_variable, &set_process_variable, &process_can_load
    };
    const render_probe::GpuEnvironment asked =
        render_probe::linux_gpu_environment(low_power, cards, hooks);
    render_probe::apply_gpu_environment(asked, hooks);
    card_asked_of_drivers = asked.card;
    std::cout << graphics_log_prefix;
    if (!asked.to_set.empty()) {
        std::cout << "the window's card is asked for through " << environment_words(asked);
        if (!asked.kept.empty())
            std::cout << "; " << names_words(asked.kept) << " already set, and left as set";
    } else if (!asked.kept.empty()) {
        std::cout << "the window's card is left to the environment: " << names_words(asked.kept)
                  << " already set";
    } else if (!cards.listed) {
        std::cout << "the window's card is left to the system: the machine's graphics cards "
                     "could not be listed";
    } else {
        std::cout << "the window's card is left to the system: no second graphics card is listed";
    }
    std::cout << '\n';
}

#endif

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
#if defined(__linux__) && !defined(__ANDROID__)
    // The window's OpenGL renderer takes the card from the drivers.
    ask_window_drivers_for_card(*low_power);
#endif
    if (players_own_profile)
        write_windows_choice(card);
}

void note_graphics_card_change(settings::GraphicsCard card, bool players_own_profile) {
    if (players_own_profile)
        write_windows_choice(card);
}

std::string window_card_elsewhere(std::string_view adapter) {
    if (!card_asked_of_drivers)
        return {};
    const render_probe::GraphicsCardList& cards = machine_graphics_cards();
    const std::optional<std::size_t> drawn = render_probe::card_of_adapter(cards, adapter);
    if (!drawn || *drawn == *card_asked_of_drivers)
        return {};
    return cards.names[*drawn];
}

void log_window_card(std::string_view adapter) {
    const std::string elsewhere = window_card_elsewhere(adapter);
    if (elsewhere.empty())
        return;
    const render_probe::GraphicsCardList& cards = machine_graphics_cards();
    std::cout << graphics_log_prefix << "the window is drawn on " << elsewhere
              << ", not on the card asked for, " << cards.names[*card_asked_of_drivers] << '\n';
}

const oa::platform::render_probe::GraphicsCardList& machine_graphics_cards() {
    static const oa::platform::render_probe::GraphicsCardList cards =
        oa::platform::render_probe::list_graphics_cards();
    return cards;
}

} // namespace oa::app
