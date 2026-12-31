// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/data/mutators/choice.hpp"
#include "oa/kingdoms/app/menu_event.hpp"
#include "oa/app/shell/battle_renderer.hpp"
#include "brain_shadow.hpp"
#include "match_card.hpp"
#include "match_turned.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/present/materials/lighting.hpp"
#include "oa/kingdoms/session/demo.hpp"
#include "oa/kingdoms/ui/screens_options.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <iosfwd>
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

namespace oa::present::scene {
struct TerrainSource;
} // namespace oa::present::scene

namespace oa::kingdoms::app::match_calls {
struct Setup;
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
struct RunKeys;

/// How the battle is drawn, and its picture.
struct GroundPicture {
    /// What the shell asks of the renderer; null draws in Software.
    const oa::app::BattleRendererChoice* choice{};
    /// The card a Full 3D battle is drawn on.
    CardPort card{};
    /// The battlefield as the turned view shows it, in place of the card's own
    /// drawing while the view is turned.
    TurnedPicture turned{};
    /// The player has a map's sun cast shadows, for a battle that reads no
    /// other settings.
    bool sun_shadows{};
    /// Smooth motion, as Kingdoms keeps it. Off shows each tick where it stands.
    bool smooth_motion{};
    /// Water row strengths, in percent, as Kingdoms keeps them. Zero draws no sea.
    uint32_t water_ripples{};
    /// Coastal waves, in percent. Zero draws none.
    uint32_t coastal_waves{};
    /// Underwater shimmer, in percent. Zero draws none.
    uint32_t underwater_shimmer{};
    /// Naval reflections, in percent. Zero draws none.
    uint32_t naval_reflections{};
    /// Preferences a headless match reads its picture rows from. Empty leaves
    /// those rows as Kingdoms starts them. A battle played live reads its own.
    std::optional<std::filesystem::path> preferences{};
    /// The samples along each axis of a pixel the Enhanced anti-aliasing row
    /// asks the card to draw the battlefield with: 1 for none.
    uint32_t supersample{1};
    /// How the last battle frame was drawn; empty before the first.
    std::optional<BattleShown> shown{};
    /// The number of the match drawn, whose ground the card holds.
    uint64_t match{};
    /// The whole picture of a run with no window, empty where the packed
    /// frame holds it.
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
    /// Report where the ground's tiles meet in a turned view's picture.
    bool tile_edges{};
    /// Report where every picture of a battle shows the map's middle.
    bool view_places{};
    /// Leave the view as it is where a check of the live renderer turns it.
    bool from_above{};
    /// Turn the view all the way round after the last frame, at this zoom.
    std::optional<float> full_turn{};
    int camera_stops{}; ///< stops of the camera instead, at that zoom
    /// Add visible local units to the selection before drawing the last frame.
    bool select_visible{};
    /// The brain that plays beside every built-in computer player.
    BrainShadowChoice brain_shadow{};
    /// Keep a bounded run ticking once the match has its result.
    bool play_past_end{};
    /// Local orders for the match being presented, in tick order.
    std::span<const MatchMove> moves{};
    /// Button, motion and key events before the indicated battle frame.
    std::vector<std::pair<std::size_t, MenuEvent>> input{};
    /// The order button the preferences chose (UseLeftClickIface) for a battle
    /// started without the menu. Absent keeps the left button.
    std::optional<uint8_t> left_click_orders{};
    /// The key layout the command line chose for the run. Null for none.
    const RunKeys* run_keys{};
    /// Present each stage during synchronous setup. Empty in a headless run.
    std::function<void(const present::surface::Frame&)> present_loading{};
    /// Notes one watched tick for a recording's timeline. Empty unless an
    /// index pass armed it. Called with the match after that tick's records.
    void (*note_tick)(void* context, const match_calls::Setup& setup){};
    void* note_tick_context{}; ///< passed to `note_tick`

    /// Returns the renderer asked for.
    ///
    /// @return one of those this game draws with; empty for its default,
    ///     which is Software
    [[nodiscard]] std::optional<oa::ui::engine_settings::Renderer> renderer() const;

    /// Copies the card's picture into the clear samples of the battlefield,
    /// for whatever mixes with the frame or keeps it. The frame then holds
    /// the whole battle. Without a card's picture nothing changes.
    ///
    /// @param[in,out] frame the battle's frame, as step_battle left it
    void settle(present::surface::Frame& frame);

    /// Returns the whole battle as the player sees it, leaving the frame as it
    /// is: the card's picture keeps its own colours, which the frame cannot.
    ///
    /// @param frame the battle's frame, as step_battle left it
    /// @return an opaque XRGB pixel for each of the frame's; empty once the
    ///     card's picture is gone
    [[nodiscard]] std::vector<uint32_t> whole_picture(const present::surface::Frame& frame) const;

    /// Makes `pixels` from a map's bare ground with the renderer asked for,
    /// and compares the renderers when the choice says so. Every renderer
    /// must draw the same ground, pixel for pixel.
    ///
    /// @param frame the ground as Software drew it
    /// @param ground the map's ground
    /// @param colours its 256 colours, as the frame holds them
    /// @param camera the map pixel at the frame's top left
    /// @param[out] report names the renderers and what they drew
    void show_ground(
        const present::surface::Frame& frame,
        const oa::present::scene::TerrainSource& ground,
        std::span<const uint16_t, 256> colours,
        std::pair<int32_t, int32_t> camera,
        std::ostream& report
    );

  private:

    /// Reads the card's picture back, moved by the margin past the map as a
    /// window shows it.
    ///
    /// @param[out] picture the picture, a pixel for each of the frame's
    /// @param width the frame's width
    /// @return false once the card's picture is gone
    [[nodiscard]] bool read_moved(std::vector<uint32_t>& picture, int32_t width) const;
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
/// A pack the player turned off gives none, and only the packs' manifests are read.
///
/// @param graphics the player's Graphics folder; one that is not there has no packs
/// @param map the map file's path
/// @return the light, off when no pack gives the map a sun
[[nodiscard]] oa::present::materials::MapLight
installed_sun(const std::filesystem::path& graphics, std::string_view map);

/// What a saved battle needs to know of its map.
struct MapMeasure {
    uint32_t columns{};   ///< attribute cells across
    uint32_t rows{};      ///< attribute cells down
    std::size_t starts{}; ///< players it has a start for, zero for a chapter's map
    /// Where each of them starts, east and south in cells.
    std::vector<std::array<int32_t, 2>> places{};
};

/// Lists the installed packs' maps made for Kingdoms.
///
/// @param packages the player's package folder
/// @param expansion whether Iron Plague is available
/// @return each map's room name and caption: its title, with its size and player
///         count, or with what it needs when it cannot be played now
[[nodiscard]] std::vector<ui::screens_skirmish::PackMap>
pack_maps(const std::filesystem::path& packages, bool expansion);

/// Tells why a pack's map cannot be played on this machine.
///
/// The room, the save loader and the recording player say it in the player's
/// language. The map's files are not opened.
///
/// @param packages the player's package folder
/// @param name the map name
/// @param expansion whether Iron Plague is available
/// @return the sentence, empty for an ordinary map or a pack that can be opened
[[nodiscard]] std::string
pack_map_problem(const std::filesystem::path& packages, std::string_view name, bool expansion);

/// Selects the pack layer for a map, clearing the previous selection.
///
/// @param[in,out] store the running game's files
/// @param packages the player's package folder
/// @param name the map name, empty to release the layer
/// @param expansion whether Iron Plague is available
/// @return the problem with a pack, empty for an ordinary map or a successful mount
[[nodiscard]] std::string select_pack_map(
    AssetStore& store, const std::filesystem::path& packages, std::string_view name, bool expansion
);

/// Tells whether a map a network room can play has a script of its own.
///
/// @param store the installation with its archives mounted
/// @param name the map's name, without folder or extension
/// @param downloads the folder of fetched maps
[[nodiscard]] bool map_has_script(
    const AssetStore& store, std::string_view name, const std::filesystem::path& downloads
);

/// Reads the size of an installed map and the players it has room for.
///
/// @param store the installation with its archives mounted
/// @param name the map name under maps, or a chapter's name under missions,
///     without an extension
/// @param chapter whether the map is a chapter's
/// @param side the most cells a map may have along a side, null for the game's own
/// @param[out] map the size and the starts
/// @return why the map cannot be played, or empty
[[nodiscard]] std::string measure_map(
    const AssetStore& store,
    const std::string& name,
    bool chapter,
    const oa::data::limits::MapSide* side,
    MapMeasure& map
);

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
/// @param user_folder where Kingdoms keeps saves and fetched maps
/// @param packages_folder the folder that holds the installed brains and key layouts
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
    const ui::screens_options::BattleVisuals& visuals = {},
    WarRoomScoreRead* scores = nullptr,
    const std::filesystem::path& packages_folder = {}
);

} // namespace oa::kingdoms::app
