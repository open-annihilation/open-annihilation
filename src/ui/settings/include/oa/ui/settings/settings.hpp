// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What TA: Kingdoms gives Settings beside its pages (pages.hpp): the
// languages and mods it publishes, the settings in effect for it, and the
// choices its window is presented with. The OA layer hosts Settings itself.
#pragma once

#include "oa/ui/engine_settings.hpp"
#include "oa/ui/game_switch/game_switch.hpp"
#include "oa/ui/settings/profile.hpp"

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>

namespace oa::ui::settings {

/// The settings the Kingdoms window uses when presenting the menu.
struct MenuDisplay {
    uint32_t frame_rate{60};                ///< frames a second
    engine_settings::MenuScaling scaling{}; ///< how the picture is scaled
    bool sync{true};                        ///< vertical sync
    bool native_density{true};              ///< the display's own pixels
    /// The window's frame stays while a battle is played. Menus always show it.
    bool framed{true};
};

/// Returns how the window presents the game under some settings.
///
/// @param active the settings
/// @return the choices
[[nodiscard]] MenuDisplay display_choices(const engine_settings::EngineSettings& active);

/// Kingdoms fills this. The shared settings screen does not include that game.
struct KingdomsLanguageHooks {
    /// The speech line for the language the running game is playing.
    /// The choice is the stored setting; the line names what is playing now.
    const char* (*speech)(const char* choice){};
};

/// Remembers the hooks. An empty hook leaves the shared screen on its own list.
void set_kingdoms_language_hooks(KingdomsLanguageHooks hooks);

/// The hooks Kingdoms registered, or empty.
[[nodiscard]] KingdomsLanguageHooks kingdoms_language_hooks();

/// The Mods rows Kingdoms publishes. Empty leaves the screen on No Mod alone.
/// The ids are the row's choices. OK stores folders[i] in the mod-folder
/// preference; it does not store the id.
struct KingdomsModChoices {
    std::span<const std::string_view> ids{};     ///< choice ids, No Mod first
    std::span<const std::string_view> names{};   ///< the names the rows show
    std::span<const std::string_view> details{}; ///< the line under each name
    std::span<const std::string_view> folders{}; ///< absolute folder; empty for No Mod
};

/// Remembers the Mods rows. Spans of different lengths are ignored.
void set_kingdoms_mod_choices(KingdomsModChoices choices);

/// The Mods rows Kingdoms published, or empty.
[[nodiscard]] KingdomsModChoices kingdoms_mod_choices();

/// A first launch can go directly to the one discovered game. A picker,
/// explicit game, folder or remembered choice takes precedence.
struct Discovery {
    bool interactive{};
    bool forced{};
    bool remembered{};
    bool explicit_folder{};
    bool has_ta{};
    bool found_kingdoms{};
    /// True when the one discovered game can start without the picker.
    [[nodiscard]] bool start_kingdoms() const noexcept;
};

/// Reads the settings in effect: the shell's, or the profile's without one.
///
/// @param hooks the shell's settings, if it supplies them
/// @param profile the player's preferences; null for none
/// @param inputs what a setting the profile does not hold falls back to
/// @return the settings
[[nodiscard]] engine_settings::EngineSettings active_settings(
    const game_switch::SwitchHooks& hooks,
    const std::filesystem::path* profile,
    const engine_settings::Inputs& inputs = {}
);

/// The installed files the running game has found.
struct GameDetails {
    std::string folder{};
    std::string other{};
    bool gog{};
    bool expansion{};
};

} // namespace oa::ui::settings
