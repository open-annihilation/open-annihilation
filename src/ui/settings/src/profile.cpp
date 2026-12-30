// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/settings/profile.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace oa::ui::settings {
namespace {

namespace key = engine_settings::key;
using oa::platform::preferences::Values;

constexpr std::string_view shared_prefix = "open-annihilation.";
constexpr std::string_view old_prefix = "open-annihilation.kingdoms.settings.";
constexpr const char* own_unit_limit = "open-annihilation.kingdoms.unit-limit";

/// Returns a moved screen or menu choice in the words its new key uses.
///
/// @param name the new key
/// @param value the old text
/// @return the new text; empty when the old choice needs no key
std::optional<std::string> moved_text(std::string_view name, const std::string& value) {
    if (name == key::menu_scaling && value == "whole")
        return "whole-steps";
    if (name == key::window_frame)
        return value == "0" ? "hidden-in-play" : "always-shown";
    // The old choice was the desktop or a window of the menu's own size,
    // which is what a missing key gives.
    if (name == key::screen_size && value != "desktop")
        return std::nullopt;
    return value;
}

/// Moves the size Kingdoms' own options kept under a pair of keys to the
/// size both games share.
///
/// The pair goes whenever either half is there. It becomes the shared size
/// only where that is absent and the pair is a size the setting takes: zero
/// by zero meant no choice, and half a pair or a side out of range says
/// nothing.
///
/// @param[in,out] profile the player's preferences
/// @return true when a key was erased
bool move_old_screen_size(Values& profile) {
    const auto width = profile.extract("VisualOptions\\InGameScreenWidth");
    const auto height = profile.extract("VisualOptions\\InGameScreenHeight");
    if (!width && !height)
        return false;
    if (width && height)
        if (const auto size =
                engine_settings::screen_size_from_text(width.mapped() + "x" + height.mapped()))
            profile.try_emplace(
                std::string(key::screen_size), engine_settings::screen_size_text(*size)
            );
    return true;
}

bool renderer_chosen(const Values& profile) {
    return profile.contains(std::string(key::renderer)) ||
           profile.contains(std::string(key::hardware_acceleration));
}

} // namespace

bool move_old_profile_settings(Values& profile) {
    struct Moved {
        std::string_view from;
        std::string_view to;
    };

    // The main menu's choices, which the window used.
    static constexpr std::array menu_choices{
        Moved{"kingdoms.controls.escape", key::escape_opens_menu},
        Moved{"kingdoms.graphics.frames", key::max_frame_rate},
        Moved{"kingdoms.graphics.screen", key::screen_size},
        Moved{"kingdoms.graphics.sync", key::vertical_sync},
        Moved{"kingdoms.graphics.scaling", key::menu_scaling},
        Moved{"kingdoms.graphics.density", key::native_density},
        Moved{"kingdoms.graphics.frame", key::window_frame},
    };
    bool moved = profile.erase("kingdoms.mods.row") != 0;
    const bool has_renderer = renderer_chosen(profile);
    for (const auto& [from, to] : menu_choices) {
        const auto old = profile.extract(std::string(from));
        if (!old)
            continue;
        moved = true;
        if (auto text = moved_text(to, old.mapped()))
            profile.try_emplace(std::string(to), std::move(*text));
    }
    for (auto next = profile.lower_bound(std::string(old_prefix));
         next != profile.end() && next->first.starts_with(old_prefix);) {
        const auto old = profile.extract(next++);
        moved = true;
        const std::string name = std::string(shared_prefix) + old.key().substr(old_prefix.size());
        if (has_renderer && (name == key::renderer || name == key::hardware_acceleration))
            continue;
        profile.try_emplace(engine_settings::kept_key(name, own_key_prefix), old.mapped());
    }
    // Kingdoms kept a unit limit of its own before the games shared one.
    if (const auto own = profile.extract(own_unit_limit)) {
        moved = true;
        profile.try_emplace(std::string(key::unit_limit), own.mapped());
    }
    return move_old_screen_size(profile) || moved;
}

ProfileSettings read_profile_settings(const Values& profile, engine_settings::Inputs inputs) {
    inputs.own_keys = own_key_prefix;
    ProfileSettings read{
        .current = engine_settings::read_settings(profile, inputs, false),
        .defaults = engine_settings::default_settings(inputs)
    };
    // A light machine's default size is the other game's alone.
    read.defaults.screen_size = engine_settings::desktop_screen_size;
    const auto size = profile.find(std::string(key::screen_size));
    if (size == profile.end() || !engine_settings::screen_size_from_text(size->second))
        read.current.screen_size = engine_settings::desktop_screen_size;
    // So is Classic with a named file, which its own pictures are compared
    // in: Kingdoms shows its own fonts only where the player chose them.
    read.defaults.look = engine_settings::Look::modern;
    if (!profile.contains(std::string(key::look)))
        read.current.look = engine_settings::Look::modern;
    if (renderer_chosen(profile))
        read.renderer = read.current.renderer;
    return read;
}

std::optional<engine_settings::Renderer>
starting_renderer(const ProfileSettings& stored, bool own_profile_attended) {
    if (!stored.renderer && !own_profile_attended)
        return std::nullopt;
    return engine_settings::shown_renderer(
        stored.renderer.value_or(stored.current.renderer), profile_renderers
    );
}

} // namespace oa::ui::settings
