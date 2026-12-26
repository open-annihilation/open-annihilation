// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/settings/profile.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>

namespace oa::ui::settings {
namespace {

namespace key = engine_settings::key;
using oa::platform::preferences::Values;

constexpr std::string_view shared_prefix = "open-annihilation.";
constexpr std::string_view kingdoms_prefix = "open-annihilation.kingdoms.";
constexpr std::string_view old_prefix = "open-annihilation.kingdoms.settings.";
constexpr const char* own_unit_limit = "open-annihilation.kingdoms.unit-limit";

/// The search limit, Enhanced Mode, Hardware cursor and Developer's settings, which each game
/// keeps for itself.
constexpr std::array own_settings{
    key::path_search_nodes,
    key::enhanced_mode,
    key::hardware_cursor,
    key::developer_mode,
    key::frame_stats,
    key::frame_graph,
};

/// The key Kingdoms keeps a setting under.
///
/// @param name the setting's key
/// @return its own key for a setting Kingdoms keeps apart, else the shared key
std::string kept_under(std::string_view name) {
    if (std::ranges::find(own_settings, name) == own_settings.end())
        return std::string(name);
    return std::string(kingdoms_prefix) + std::string(name.substr(shared_prefix.size()));
}

/// The profile as the settings' reader and writer name its keys: Kingdoms'
/// own settings in place of the other game's, no mod folder, and the modern
/// fonts On. That switch is for the other game's text, and Off it takes 150%
/// out of Interface size, which Kingdoms draws whatever the switch says.
///
/// @param profile the player's preferences
/// @return the values
Values kingdoms_values(const Values& profile) {
    Values values = profile;
    values.erase(std::string(key::mod_directory));
    values.erase(std::string(key::picked_mod_directory));
    for (const std::string_view name : own_settings) {
        values.erase(std::string(name));
        if (auto own = values.extract(kept_under(name))) {
            own.key() = std::string(name);
            values.insert(std::move(own));
        }
    }
    values.insert_or_assign(std::string(key::modern_fonts), "1");
    return values;
}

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

bool move_old_kingdoms_settings(Values& profile) {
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
        profile.try_emplace(kept_under(name), old.mapped());
    }
    // Kingdoms kept a unit limit of its own before the games shared one.
    if (const auto own = profile.extract(own_unit_limit)) {
        moved = true;
        profile.try_emplace(std::string(key::unit_limit), own.mapped());
    }
    return move_old_screen_size(profile) || moved;
}

ProfileSettings
read_kingdoms_settings(const Values& profile, const engine_settings::Inputs& inputs) {
    ProfileSettings read{
        .current = engine_settings::read_settings(kingdoms_values(profile), inputs, false),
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
        stored.renderer.value_or(stored.current.renderer), kingdoms_renderers
    );
}

void write_kingdoms_settings(
    Values& profile,
    const ProfileSettings& opened,
    const engine_settings::EngineSettings& chosen,
    bool restored,
    std::string_view profile_id
) {
    // Read as the renderer that draws in its place since the start, the word
    // goes with this save. The other game tells the player who chose it.
    std::ignore = engine_settings::move_retired_renderer(profile);
    const Values before = kingdoms_values(profile);
    Values after = before;
    engine_settings::write_settings(
        after, opened.current, chosen, opened.defaults, restored, profile_id
    );
    // What Kingdoms reads the other game's switch as is never stored.
    for (const auto& [name, value] : before)
        if (name != key::modern_fonts && !after.contains(name))
            profile.erase(kept_under(name));
    for (const auto& [name, value] : after)
        if (name != key::modern_fonts)
            profile[kept_under(name)] = value;
}

bool accept_kingdoms_settings(
    const std::filesystem::path& file,
    ProfileSettings& stored,
    const engine_settings::EngineSettings& chosen,
    bool restored,
    const GameOptions& game
) {
    const auto& before = stored.current;
    if (!file.empty()) {
        auto profile = oa::platform::preferences::load(file);
        write_kingdoms_settings(profile, stored, chosen, restored, game.profile_id);
        if (game.write && (restored || chosen.effects_volume != before.effects_volume ||
                           chosen.music_volume != before.music_volume ||
                           chosen.music_enabled != before.music_enabled ||
                           chosen.unit_speech != before.unit_speech ||
                           chosen.left_click_orders != before.left_click_orders ||
                           chosen.hardware_cursor != before.hardware_cursor))
            game.write(profile, chosen);
        oa::platform::preferences::save(file, profile);
    }
    const bool renderer = chosen.renderer != before.renderer;
    stored.current = chosen;
    return renderer;
}

} // namespace oa::ui::settings
