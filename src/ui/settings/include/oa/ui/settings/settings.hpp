// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What TA: Kingdoms gives Settings beside the pages in
// oa/kingdoms/ui/settings/pages.hpp: the facts its pages show, the settings
// in effect for it, and the choices its window is presented with. The OA
// layer hosts Settings itself.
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

/// A first launch can go directly to the one discovered game. A picker,
/// explicit game, folder or remembered choice takes precedence.
struct Discovery {
    bool interactive{};
    bool forced{};
    bool remembered{};
    bool explicit_folder{};
    bool usual_installed{}; ///< the game a start plays when nothing chooses another is there
    bool other_found{};     ///< another game was discovered
    /// True when the other game can start without the picker.
    [[nodiscard]] bool start_other() const noexcept;
};

/// Reads the settings in effect: the shell's, or the profile's without them.
///
/// @param services the game's
/// @param inputs what a missing setting falls back to, the game's unit limits
///     among them. The shell's settings were read with the same.
/// @return the settings
[[nodiscard]] engine_settings::EngineSettings active_settings(
    const game_switch::GameServices& services, const engine_settings::Inputs& inputs = {}
);

/// The mods Kingdoms lists, No Mod first. The ids are the choices of Rules. OK
/// stores folders[i] in the mod-folder preference; it does not store the id.
/// Every span is as long as `ids`.
struct ModChoices {
    std::span<const std::string_view> ids{};     ///< choice ids, No Mod first
    std::span<const std::string_view> names{};   ///< the names the rows show
    std::span<const std::string_view> details{}; ///< the line under each name
    std::span<const std::string_view> folders{}; ///< absolute folder; empty for No Mod
};

/// What the running game knows of its installation, for its pages.
struct GameDetails {
    std::string folder{};
    std::string other{};
    bool expansion{};
    library::Games games{}; ///< the Library's rows, whose versions the pages show
    ModChoices mods{};      ///< empty leaves the page on No Mod alone
    /// Returns the language the installation's voices are in now, and after a
    /// semicolon what they lack. Null is English.
    const char* (*speech)(){};
};

} // namespace oa::ui::settings
