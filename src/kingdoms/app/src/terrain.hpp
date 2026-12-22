// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/data/mutators/choice.hpp"
#include "oa/kingdoms/app/menu_event.hpp"
#include "oa/app/shell/ground_picture.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/present/materials/lighting.hpp"
#include "oa/kingdoms/session/demo.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa {
class AssetStore;
}

namespace oa::data::limits {
struct MapSide;
}

namespace oa::data::mod_profile {
struct ModProfile;
}

namespace oa::kingdoms {
struct KingdomsMatchSettings;
}

namespace oa::kingdoms::ui::screens_skirmish {
struct Battle;
}

namespace oa::kingdoms::app {

/// Tiles across one terrain view. The picture never grows past this.
inline constexpr int32_t terrain_view_columns = 40;
/// Tiles down one terrain view. The picture never grows past this.
inline constexpr int32_t terrain_view_rows = 30;

/// The first tile of a view of `view` tiles centred on the tile that holds
/// attribute cell `cell`, kept inside a map of `tile_extent` tiles.
///
/// @param cell the attribute cell the view centres on
/// @param tile_extent tiles along that axis of the map
/// @param view tiles the view holds along that axis
/// @return the first tile of the view
[[nodiscard]] int32_t terrain_view_origin(int32_t cell, int32_t tile_extent, int32_t view);

/// Tiles of one view along an axis: the map's, and no more than `view`.
///
/// @param tile_extent tiles along that axis of the map
/// @param view the most tiles the view holds
/// @return the tiles the view draws
[[nodiscard]] int32_t terrain_view_span(int32_t tile_extent, int32_t view);

struct Campaign;
struct LiveBattle;
struct SkirmishSides;
struct BattleKeyboard;
class LanRoom;
class GameSound;
struct MatchMove;

/// The selected presenter and its packed display pixels, empty without a presenter.
struct GroundPicture {
    oa::app::GroundPresenter presenter{};
    std::vector<uint32_t> pixels{};
    /// The player's installed graphics packs, which can give a map a sun.
    std::filesystem::path graphics{};
    /// Battle dimensions chosen by the shell, independent of the menu canvas.
    std::optional<std::pair<int32_t, int32_t>> viewport{};
    /// Resting pointer on the battle desktop, absent until a move arrives.
    std::optional<std::pair<int32_t, int32_t>> pointer{};
    /// Start of a left drag that is still held at the final pointer position.
    std::optional<std::pair<int32_t, int32_t>> drag_start{};
    /// Follow the specified live unit through the owning seat's sight on the last frame.
    std::optional<std::size_t> view_unit{};
    /// Display the viewer's damage bars on the battlefield.
    bool show_damage{};
    /// Add visible local units to the selection before drawing the last frame.
    bool select_visible{};
    /// Local orders for the match being presented, in tick order.
    std::span<const MatchMove> moves{};
    /// Button, motion and key events before the indicated battle frame.
    std::vector<std::pair<std::size_t, MenuEvent>> input{};
    /// Live camera for the draw under way, filled from the shared camera each draw.
    oa::app::GroundLiveCamera live_camera{};
    /// The refusal sentence has already been told for this battle.
    bool told_refusal{};
    /// The order button the preferences chose (UseLeftClickIface) for a battle
    /// started without the menu. Absent keeps the left button.
    std::optional<uint8_t> left_click_orders{};
};

/// The side a profile plays: its Kingdoms map side, or null for the side the
/// original game ships.
///
/// @param profile the mod profile, or null
/// @return the side, or null
[[nodiscard]] const oa::data::limits::MapSide*
played_side_of(const oa::data::mod_profile::ModProfile* profile);

/// The name a map goes by: its file's, without folder or extension.
///
/// @param path a map file's path, with either slash
/// @return the name
[[nodiscard]] std::string map_stem(std::string_view path);

/// The sun the player's installed graphics packs give a map.
///
/// @param graphics the player's Graphics folder; one that is not there has no packs
/// @param map the map file's path
/// @return the light, off when no pack gives the map a sun
[[nodiscard]] oa::present::materials::MapLight
installed_sun(const std::filesystem::path& graphics, std::string_view map);

struct WarRoomScoreRead;

/// Checks a map and optionally draws the ground around StartPos1, in the
/// colours of the map's kingdom (`palettes/<kingdom>.pcx`).
///
/// @param lan connected battle room, null for a local match
/// @param keyboard live keys from the window or input script
/// @param store the installation with its archives mounted
/// @param name the map name under maps, without an extension
/// @param snapshot whether to draw the ground
/// @param match_ticks ticks requested for a skirmish, empty for the ground alone
/// @param[out] frame the terrain picture or the last load screen when no snapshot was requested
/// @param[out] report the map and view coordinates on success
/// @param[out] match_completed true only after both commanders and the tick budget were verified
/// @param[out] picture optional display picture for the requested view
/// @param seed optional random seed for a match
/// @param give_orders move the mission unit to its objective or the skirmish commander inward
/// @param trace_digest destination for a match trace, empty for none
/// @param sound_device session audio, null for silent playback
/// @param sides requested player and computer names, null for the default seats
/// @param solo_rules solo skirmish settings, null for the standard rules
/// @param language interface language for loading and battle captions
/// @param battle the edited room, null for fixed or campaign starts
/// @param profile the mod profile this run plays, or null: its map side, and
///        the mod a save records
/// @param mutators the player's chosen mutators, top first; a resume replaces this
/// @param mutators_folder the Mutators folder a saved loadout is resolved from
/// @param no_mutators play none, including a loadout a resume would apply
/// @param brain_match two library specs, empty for the computer player
/// @param user_folder the player's folder, where installed brains are kept
/// @param map_name the map name a brain-match report prints; empty uses `name`
/// @param brain_levels one level for each brain-match seat, empty for the default
/// @param[out] live owner of the match after setup, absent for bounded replays
/// @param story the selected chapter, empty for a map under maps
/// @return the reason the view could not be drawn, empty on success
[[nodiscard]] std::string check_terrain(
    BattleKeyboard& keyboard,
    AssetStore& store,
    const std::string& name,
    bool snapshot,
    std::optional<std::size_t> match_ticks,
    std::optional<present::surface::Frame>& frame,
    std::string& report,
    bool& match_completed,
    std::optional<uint32_t> seed = {},
    const std::filesystem::path& trace_digest = {},
    Campaign* story = nullptr,
    bool give_orders = false,
    GroundPicture* picture = nullptr,
    LiveBattle* live = nullptr,
    const SkirmishSides* sides = nullptr,
    LanRoom* lan = nullptr,
    GameSound* sound_device = nullptr,
    const KingdomsMatchSettings* solo_rules = nullptr,
    const std::string& language = {},
    const ui::screens_skirmish::Battle* battle = nullptr,
    const oa::data::mod_profile::ModProfile* profile = nullptr,
    const std::vector<oa::data::mutators::ResolvedMutator>& mutators = {},
    const std::filesystem::path& mutators_folder = {},
    bool no_mutators = false,
    std::string_view brain_match = {},
    const std::filesystem::path& user_folder = {},
    std::string_view map_name = {},
    std::string_view brain_levels = {},
    const session::demo::Watch* watch = nullptr,
    uint8_t show_blood = 0,
    WarRoomScoreRead* scores = nullptr
);

} // namespace oa::kingdoms::app
