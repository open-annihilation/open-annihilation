// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// ui.megamap in a running match: its toggle and the wheel open and close it; open,
// it draws the whole map over the battlefield with small pictures of its
// indestructible features, the sight shading, the category icons of the
// units the minimap shows and the selection's sensor rings; its clicks act
// as the battlefield's do in the chosen interface type, at the map point
// they stand for. The enhanced minimap redraws the radar's picture at its
// own size. The toggle answers whatever the Mouse wheel zoom setting is;
// while that setting is on, the wheel zooms the battlefield in place of
// opening the megamap, and the minimap keeps the game's own picture.

#include "engine_settings_state.hpp"
#include "pad_state.hpp"
#include "oa/app/runtime.hpp"

#include "oa/app/brain_lab_desk.hpp"
#include "oa/present/blit.hpp"
#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/present/gaf_sprites.hpp"
#include "oa/present/raster.hpp"
#include "oa/present/world_renderer.hpp"
#include "oa/present/world_renderer/world_radar.hpp"
#include "oa/sim/selection/shortcuts.hpp"
#include "oa/sim/spatial_state/spatial.hpp"
#include "oa/sim/weapon_execution/weapon_keys.hpp"
#include "oa/ui/hud/order_overlays.hpp"
#include "oa/ui/hud/megamap.hpp"
#include "oa/ui/hud/shape_cues.hpp"
#include "oa/ui/hud/shared_views.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <exception>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace oa::app {
namespace {

namespace hud = oa::ui::hud;
namespace wr = oa::present::world_renderer;

/// The icon file's place in the game folder.
constexpr const char* kIconFolder = "Icon/";
constexpr const char* kIconConfig = "Icon/iconcfg.ini";
/// The built-in icon set's files (the icon file's UseDefaultIcon).
constexpr const char* kDefaultCommanderIcon = "COMMANDER.PCX";
constexpr const char* kDefaultAirCombatIcon = "AIRCRAFTCOMBAT.PCX";
constexpr const char* kDefaultAirBuilderIcon = "AIRCONS.PCX";
constexpr const char* kDefaultBuilderIcon = "CONS.PCX";
constexpr const char* kDefaultCombatIcon = "MOBILECOMBAT.PCX";
constexpr const char* kDefaultFactoryIcon = "FACTORY.PCX";
constexpr const char* kDefaultBuildingIcon = "BUILDING.PCX";
constexpr const char* kDefaultNothingIcon = "NONE.PCX";
constexpr const char* kDefaultUnknownIcon = "UNKNOWN.PCX";
/// Interface sounds of opening and closing the megamap.
constexpr const char* kOpenSound = "Options";
constexpr const char* kCloseSound = "Previous";
/// Map pixels across and down one of the map's tiles.
constexpr int32_t tile_side = 32;
/// Palette indices of one of the map's tiles, 32 by 32 pixels.
constexpr std::size_t tile_pixels = 32U * 32U;
/// Map pixels of a sight cell of the radar's grids.
constexpr int32_t kSightCellPixels = 32;
/// Rows of the picture each band of its shading holds.
constexpr uint32_t kShadedBandRows = 32;
/// Battlefield pixels the pointer may move and still click.
constexpr int32_t kClickSlack = 3;
/// Palette index of the bars beside the map's picture: a dark grey.
constexpr uint8_t bar_color = 95;
/// Characters of a unit type's side the commander icons compare.
constexpr std::size_t kSideNameCompared = 8;
/// The built-in icon set's missile in flight.
constexpr const char* kDefaultNukeIcon = "NUKEICON.PCX";
/// UI colour (Game.ui_colors) of a drag box being drawn.
constexpr std::size_t kMegamapBoxColor = 15;
/// Palette index of an ally's queued building while the order-queue
/// modifier is held.
constexpr uint8_t kAlliedSiteColor = 221;
/// OrderRecordView.flags bit: the order overlays saw the order's target and
/// keep where (OrderRecordView.seen_x, seen_z).
constexpr uint8_t kOrderTargetSeenBit = 0x20;
/// "pathicon", the last of the cursor sequences (Runtime::kCursorNames).
constexpr uint8_t kPathIconCursor = 21;
/// Orders of a queue read at first; a longer queue is read again.
constexpr std::size_t kQueueRecordsFirstCapacity = 32;

/// Widens a box one pixel thin by a pixel, toward the far edge unless it
/// lies there.
///
/// @param[in,out] low the box's first column or row
/// @param[in,out] high its last
/// @param size the picture's columns or rows
void widen_thin_box(int32_t& low, int32_t& high, int32_t size) {
    if (low != high)
        return;
    if (high < size - 1)
        ++high;
    else if (low > 0)
        --low;
}

bool same_side(const char* side, const char* name) {
    for (std::size_t index = 0; index < kSideNameCompared; ++index) {
        const auto a = std::tolower(static_cast<unsigned char>(side[index]));
        const auto b = std::tolower(static_cast<unsigned char>(name[index]));
        if (a != b)
            return false;
        if (a == 0)
            return true;
    }
    return true;
}

bool commander_type(const oa::UnitDef& def) {
    return (def.abilities & OA_UNIT_DEF_ABILITY_SHOW_PLAYER_NAME) != 0 &&
           (def.flags & OA_UNIT_DEF_FLAG_HIDE_DAMAGE) != 0;
}

void add_type(const oa::data::defs::CategoryMask& mask, uint16_t type_id) {
    const uint32_t word = type_id >> 5;
    if (word < mask.word_count)
        mask.words[word] |= 1u << (type_id & 31u);
}

/// Returns one map pixel's palette index from the map's tiles: 0 past the
/// tile table or the tiles' pixels, and tile 0's for a tile past the tiles.
///
/// @param map the map
/// @param map_x map pixel column, from 0
/// @param map_z map pixel row, from 0
/// @return the index
uint8_t terrain_pixel(const oa::formats::tnt::Map& map, int32_t map_x, int32_t map_z) {
    const auto tiles_per_row = static_cast<int32_t>(map.tile_width);
    const auto tile_slot =
        static_cast<std::size_t>((map_z / tile_side) * tiles_per_row + map_x / tile_side);
    if (tile_slot >= map.tile_indices.size())
        return 0;
    auto tile = static_cast<std::size_t>(map.tile_indices[tile_slot]);
    if (tile >= map.tile_count)
        tile = 0;
    const auto at = tile * tile_pixels +
                    static_cast<std::size_t>((map_z % tile_side) * tile_side + map_x % tile_side);
    return at < map.tile_palette_indices.size() ? map.tile_palette_indices[at] : uint8_t{0};
}

/// Copies a run of one map row's palette indices from the map's tiles, each
/// the one terrain_pixel reads, a tile's row at a time.
///
/// @param map the map
/// @param map_z map pixel row, from 0
/// @param map_x the run's first map pixel column, from 0
/// @param count map pixels in the run
/// @param[out] out the run's indices, `count` of them
void terrain_row(
    const oa::formats::tnt::Map& map, int32_t map_z, int32_t map_x, int32_t count, uint8_t* out
) {
    const auto tiles_per_row = static_cast<int32_t>(map.tile_width);
    const auto& pixels = map.tile_palette_indices;
    const int32_t end = map_x + count;
    for (int32_t x = map_x; x < end;) {
        const int32_t across = x % tile_side;
        const int32_t run = std::min(tile_side - across, end - x);
        const auto tile_slot =
            static_cast<std::size_t>((map_z / tile_side) * tiles_per_row + x / tile_side);
        if (tile_slot >= map.tile_indices.size()) {
            std::fill(out, out + run, uint8_t{0});
        } else {
            auto tile = static_cast<std::size_t>(map.tile_indices[tile_slot]);
            if (tile >= map.tile_count)
                tile = 0;
            const auto at = tile * tile_pixels +
                            static_cast<std::size_t>((map_z % tile_side) * tile_side + across);
            if (at + static_cast<std::size_t>(run) <= pixels.size())
                std::memcpy(out, pixels.data() + at, static_cast<std::size_t>(run));
            else
                for (int32_t index = 0; index < run; ++index) {
                    const auto from = at + static_cast<std::size_t>(index);
                    out[index] = from < pixels.size() ? pixels[from] : uint8_t{0};
                }
        }
        out += run;
        x += run;
    }
}

} // namespace

bool Runtime::megamap_on() const {
    return match_ && ui_rules().megamap.enabled;
}

bool Runtime::megamap_takes_wheel() const {
    // Settings not yet read hold their defaults, the wheel zoom on.
    const bool wheel_zoom = !engine_settings_ || engine_settings_->current.wheel_zoom;
    return megamap_on() && !wheel_zoom;
}

bool Runtime::megamap_shown() const {
    return megamap_open_ && megamap_on();
}

MegamapIcon Runtime::load_megamap_icon(const std::string& file) {
    MegamapIcon icon;
    if (file.empty())
        return icon;
    try {
        const auto asset = assets_.read(std::string(kIconFolder) + file);
        const auto decoded = oa::decode_pcx(asset.bytes);
        if (!decoded.ok() || decoded.value->indices.empty())
            return icon;
        const auto& image = *decoded.value;
        icon.width = std::min<int32_t>(static_cast<int32_t>(image.width), kMegamapIconLimit);
        icon.height = std::min<int32_t>(static_cast<int32_t>(image.height), kMegamapIconLimit);
        icon.pixels.resize(
            static_cast<std::size_t>(icon.width) * static_cast<std::size_t>(icon.height)
        );
        for (int32_t y = 0; y < icon.height; ++y)
            for (int32_t x = 0; x < icon.width; ++x)
                icon.pixels[static_cast<std::size_t>(y * icon.width + x)] =
                    image.indices
                        [static_cast<std::size_t>(y) * image.width + static_cast<std::size_t>(x)];
        icon.drawn = hud::opaque_bounds(
            icon.pixels, icon.width, icon.height, megamap_.config.options.transparent_color
        );
    } catch (const std::exception&) {
        icon = {};
    }
    return icon;
}

void Runtime::prepare_megamap() {
    auto& state = megamap_;
    if (state.prepared || !match_)
        return;
    state.prepared = true;
    const auto& rules = ui_rules().megamap;
    std::string text;
    try {
        const auto asset = assets_.read(kIconConfig);
        text.assign(asset.bytes.begin(), asset.bytes.end());
    } catch (const std::exception&) {
        text.clear();
    }
    state.config =
        hud::parse_icon_config(text, static_cast<uint32_t>(std::max(0, rules.icon_categories)));
    const auto& world = match_->state();
    auto& categories = unit_table_.tables.categories;
    const uint32_t type_bits = categories.words_per_mask * 32U;
    // The sets made here first, so that their masks keep their places.
    const auto& game = world.game;
    const uint32_t sides = oa::world_side_count(&world);
    const bool built_in = state.config.options.default_icons;
    const std::size_t own_count = built_in ? 7 : sides;
    state.own_words.assign(own_count, {});
    state.own_masks.clear();
    state.own_masks.reserve(own_count);
    for (auto& words : state.own_words)
        state.own_masks.push_back(oa::data::defs::category_mask_over(words, type_bits));
    state.entries.clear();
    if (built_in) {
        oa::sim::selection::ShortcutSets sets;
        oa::sim::selection::build_shortcut_sets(world, categories, type_bits, sets);
        const char* files[] = {
            kDefaultCommanderIcon,
            kDefaultAirCombatIcon,
            kDefaultAirBuilderIcon,
            kDefaultBuilderIcon,
            kDefaultCombatIcon,
            kDefaultFactoryIcon,
            kDefaultBuildingIcon,
        };
        for (uint32_t index = 0; index < world.unit_def_count; ++index) {
            const auto& def = world.unit_defs[index];
            const bool flies = (def.flags & OA_UNIT_DEF_FLAG_CAN_FLY) != 0;
            const bool builds = (def.flags & OA_UNIT_DEF_FLAG_BUILDER) != 0;
            if (commander_type(def))
                add_type(state.own_masks[0], def.type_id);
            if (flies && (def.flags & OA_UNIT_DEF_FLAG_HAS_WEAPONS) != 0 && !builds)
                add_type(state.own_masks[1], def.type_id);
            if (flies && builds)
                add_type(state.own_masks[2], def.type_id);
            if (oa::data::defs::category_mask_contains(&sets.constructors, def.type_id))
                add_type(state.own_masks[3], def.type_id);
            if (oa::data::defs::category_mask_contains(&sets.mobile_combat, def.type_id))
                add_type(state.own_masks[4], def.type_id);
            if (oa::data::defs::category_mask_contains(&sets.factories, def.type_id))
                add_type(state.own_masks[5], def.type_id);
            if (def.yard_map != 0 && !commander_type(def))
                add_type(state.own_masks[6], def.type_id);
        }
        for (std::size_t index = 0; index < own_count; ++index)
            state.entries.push_back({load_megamap_icon(files[index]), &state.own_masks[index]});
        state.unknown = load_megamap_icon(kDefaultUnknownIcon);
        state.nothing = load_megamap_icon(kDefaultNothingIcon);
        state.nuke = load_megamap_icon(kDefaultNukeIcon);
    } else {
        // Each side's commanders first, under the side's name.
        for (uint32_t side = 0; side < sides; ++side) {
            const oa::Side* record = oa::world_side(&world, side);
            if (record != nullptr) {
                for (uint32_t index = 0; index < world.unit_def_count; ++index) {
                    const auto& def = world.unit_defs[index];
                    if (commander_type(def) && same_side(def.side, record->name))
                        add_type(state.own_masks[side], def.type_id);
                }
            }
            const char* side_name = record != nullptr ? record->name : "";
            std::string name(side_name, ::strnlen(side_name, sizeof(oa::Side::name)));
            state.entries.push_back({load_megamap_icon(name + ".PCX"), &state.own_masks[side]});
        }
        for (const auto& line : state.config.lines) {
            // A line must not add a category: adding one can move the masks
            // earlier lines point at.
            state.entries.push_back(
                {load_megamap_icon(line.file), hud::icon_category_mask(categories, line)}
            );
        }
        state.unknown = load_megamap_icon(state.config.unknown_file);
        state.nothing = load_megamap_icon(state.config.nothing_file);
        state.nuke = load_megamap_icon(state.config.nuke_file);
    }
    // The features the picture shows, as the map placed them: only the
    // indestructible ones that cannot be reclaimed.
    state.features.clear();
    if (rules.feature_blobs) {
        const auto width = static_cast<int32_t>(game.map_width);
        const auto cells = static_cast<std::size_t>(game.map_width) * game.map_height;
        for (std::size_t index = 0; index < cells && width > 0; ++index) {
            const auto& plot = world.plots[index];
            if (plot.feature >= OA_PLOT_FEATURE_RESERVED ||
                plot.feature >= world.feature_def_count ||
                !hud::megamap_draws_feature(world.feature_defs[plot.feature]))
                continue;
            state.features.push_back(
                {static_cast<int32_t>(index % static_cast<std::size_t>(width)),
                 static_cast<int32_t>(index / static_cast<std::size_t>(width)),
                 plot.feature,
                 plot.height}
            );
        }
    }
    state.terrain.clear();
    state.layout = {};
}

uint8_t Runtime::map_terrain_pixel(int32_t map_x, int32_t map_z) const {
    return terrain_pixel(*selected_tnt_, map_x, map_z);
}

std::vector<uint8_t> Runtime::downscale_megamap_terrain(const oa::ui::hud::MegamapLayout& layout) {
    if (!selected_tnt_ || layout.width <= 0 || layout.height <= 0)
        return {};
    const auto& map = *selected_tnt_;
    // The colours the map's tiles use, which the picture keeps to.
    const auto tile_bytes = std::min(
        map.tile_palette_indices.size(), static_cast<std::size_t>(map.tile_count) * tile_pixels
    );
    const auto colours = hud::perceptual_palette(
        match_palette_, std::span<const uint8_t>(map.tile_palette_indices.data(), tile_bytes)
    );
    hud::TerrainSource source{};
    source.user = const_cast<oa::formats::tnt::Map*>(&map);
    source.pixel = [](void* user, int32_t x, int32_t z) {
        return terrain_pixel(*static_cast<const oa::formats::tnt::Map*>(user), x, z);
    };
    source.row = [](void* user, int32_t z, int32_t x, int32_t count, uint8_t* out) {
        terrain_row(*static_cast<const oa::formats::tnt::Map*>(user), z, x, count, out);
    };
    return hud::downscale_terrain(
        source,
        layout.map_width,
        layout.map_height,
        layout.width,
        layout.height,
        match_palette_,
        oa::ui::megamap::terrain_dither(
            ui_rules().megamap.dither, ui_rules().megamap.dither_diffusion
        ),
        &colours,
        draw_pool_.get()
    );
}

void Runtime::build_megamap_terrain(const oa::ui::hud::MegamapLayout& layout) {
    auto& state = megamap_;
    state.layout = layout;
    state.terrain = downscale_megamap_terrain(layout);
    if (state.terrain.empty() || !match_)
        return;
    const auto& world = match_->state();
    // Each type's first standing frame, shrunk once for this picture.
    std::vector<std::optional<hud::ShrunkPicture>> shrunk(world.feature_def_count);
    for (const auto& feature : state.features) {
        if (feature.def >= world.feature_def_count)
            continue;
        const auto& def = world.feature_defs[feature.def];
        const auto* frame = feature_sequence_image(def.seq_name, 0);
        const auto spot = hud::megamap_feature_spot(
            layout,
            feature.cell_x,
            feature.cell_z,
            def.footprint_x,
            def.footprint_z,
            feature.ground_height,
            frame != nullptr ? std::max<int32_t>(frame->width, frame->height) : 0
        );
        auto& picture = shrunk[feature.def];
        if (frame != nullptr && !picture)
            picture = hud::shrink_picture(
                frame->pixels,
                frame->width,
                frame->height,
                frame->transparency_index,
                match_palette_,
                spot.longest
            );
        if (picture && !picture->rgba.empty()) {
            hud::blend_picture(
                state.terrain,
                layout.width,
                layout.height,
                *picture,
                spot.x - picture->width / 2,
                hud::feature_picture_top(spot.y, frame->origin_y, frame->height, picture->height),
                match_palette_
            );
            continue;
        }
        // A feature without a picture, such as a 3DO one, takes a mark.
        const uint8_t color = hud::feature_mark_color(def);
        for (int32_t y = spot.y - 1; y < spot.y - 1 + hud::feature_mark_size; ++y)
            for (int32_t x = spot.x - 1; x < spot.x - 1 + hud::feature_mark_size; ++x)
                if (x >= 0 && y >= 0 && x < layout.width && y < layout.height)
                    state.terrain[static_cast<std::size_t>(y * layout.width + x)] = color;
    }
}

oa::ui::hud::MegamapLayout Runtime::current_megamap_layout() const {
    // The map is drawn in the overlays' area (the battlefield, or with the
    // touch controls on, the part of it they leave clear), on the
    // battlefield's layer, whose origin is the battlefield's corner.
    if (!match_)
        return {};
    const auto& game = match_->state().game;
    const auto area = overlay_area();
    return hud::megamap_layout(
        area.x - match_layout_.battlefield_x(),
        area.y - match_layout_.battlefield_y(),
        area.width,
        area.height,
        game.map_pixel_width,
        game.map_pixel_height
    );
}

bool Runtime::megamap_terrain_fits(const oa::ui::hud::MegamapLayout& layout) const {
    const auto& made = megamap_.layout;
    return !megamap_.terrain.empty() && layout.width == made.width &&
           layout.height == made.height && layout.left == made.left && layout.top == made.top;
}

void Runtime::prepare_megamap_picture() {
    if (!megamap_on() || !selected_tnt_)
        return;
    prepare_megamap();
    const auto layout = current_megamap_layout();
    if (layout.width > 0 && !megamap_terrain_fits(layout))
        build_megamap_terrain(layout);
}

void Runtime::set_megamap_open(bool open) {
    if (open == megamap_open_ || !megamap_on())
        return;
    megamap_open_ = open;
    megamap_.pressed = false;
    megamap_.ordered_on_press = false;
    // The icons drawn while it was last open have moved since.
    megamap_.marks.clear();
    play_match_interface_sound(open ? kOpenSound : kCloseSound);
    // Opening and closing it drop the unit whose ranges are shown, and the
    // order panel shows the selection again, naming that unit when one is
    // selected alone: as it opens, before the team menu beside it holds the
    // panel, and as it closes, once that menu is gone.
    const auto show_selection = [this] {
        drop_shown_unit();
        apply_match_hud_for_selection();
    };
    if (open && match_)
        show_selection();
    // Where the game has the team menu on the bottom bar (a multiplayer game,
    // or teams.alliance-menu-all-game-types), the open megamap shows it and
    // closing the megamap takes it away again, unless the player closed it
    // first. The megamap keeps taking its clicks beside the menu.
    if (open) {
        megamap_.opened_team_menu = false;
        if ((multiplayer_session() || team_menu_every_game()) && !team_panel_open() &&
            !match_paused_) {
            toggle_team_menu();
            megamap_.opened_team_menu = team_panel_open();
        }
    } else if (std::exchange(megamap_.opened_team_menu, false) && team_panel_open()) {
        toggle_team_menu();
    }
    if (!open && match_)
        show_selection();
}

bool Runtime::megamap_beside_team_menu() const {
    return megamap_.opened_team_menu && team_panel_open();
}

void Runtime::apply_megamap_dot_colors() {
    // The profile's colours (ui.megamap dot-colours) while the hack acts in a
    // match; 3.1c's otherwise.
    auto colors = hud::kPlayerDotColors;
    if (megamap_on()) {
        const auto& given = ui_rules().megamap.dot_colours;
        for (std::size_t index = 0; index < colors.size(); ++index)
            colors[index] = static_cast<uint8_t>(std::clamp(given[index], 0, 255));
    }
    hud::set_player_dot_colors(colors);
}

bool Runtime::take_megamap_toggle(const SDL_KeyboardEvent& key) {
    if (!megamap_on() || key.repeat || !action_key_matches("megamap.toggle", key))
        return false;
    // In a replay a chord that is also a view binding is the view's, and a
    // megamap moved off them still opens. The dispatcher gives a chord one
    // action, and under the hack that is the megamap's, so the view action
    // has no event of its own: it is run here.
    if ((current_extension_state() & extension_state::replay) != 0) {
        static constexpr std::array<std::string_view, 4> view_actions{
            "watch.next-player-view",
            "watch.previous-player-view",
            "watch.whole-view",
            "watch.camera-mode",
        };
        for (const std::string_view view_action : view_actions) {
            if (action_key_matches(view_action, key)) {
                static_cast<void>(replay_viewer_command(view_action));
                return true;
            }
        }
    }
    // Brain Lab's view keys are its own the same way.
    if (brain_lab_running()) {
        static constexpr std::array<std::string_view, 3> lab_view_actions{
            "watch.lab-next-seat",
            "watch.lab-previous-seat",
            "watch.lab-whole-map",
        };
        for (const std::string_view view_action : lab_view_actions) {
            if (action_key_matches(view_action, key)) {
                std::ignore = brain_lab().action(view_action);
                return true;
            }
        }
    }
    set_megamap_open(!megamap_open_);
    return true;
}

bool Runtime::megamap_wheel(float amount, float x, float y) {
    if (!megamap_on() || amount == 0.0F)
        return false;
    // Toward the player it opens the megamap only while the wheel is the
    // megamap's: with Mouse wheel zoom on, that turn zooms the battlefield.
    if (amount < 0.0F) {
        if (!megamap_takes_wheel())
            return false;
        set_megamap_open(true);
        return true;
    }
    if (!megamap_open_)
        return false;
    // Rolled away: back to the battlefield, the map point under the pointer
    // kept under it, as zooming in about the pointer keeps it, the view held
    // within its limits as any jump is.
    const auto point = hud::megamap_map_point(
        megamap_.layout,
        static_cast<int32_t>(x) - match_layout_.left,
        static_cast<int32_t>(y) - match_layout_.top
    );
    set_megamap_open(false);
    // The map pixel the battlefield shows under the pointer from a camera at
    // the map's corner, which the camera moves by.
    const auto under = oa::present::world_renderer::screen_to_map_pixel(
        live_viewport(0, 0), {static_cast<int32_t>(x), static_cast<int32_t>(y)}
    );
    if (point && under)
        set_camera_position((*point)[0] - under->x, (*point)[1] - under->y, 0);
    else if (point)
        set_camera_position(
            (*point)[0] - visible_map_width() / 2, (*point)[1] - visible_map_height() / 2, 0
        );
    return true;
}

bool Runtime::draw_megamap() {
    if (!megamap_open_ || !megamap_on() || !selected_tnt_)
        return false;
    prepare_megamap();
    auto& state = megamap_;
    auto& world = match_->state();
    const auto& game = world.game;
    const auto& rules = ui_rules().megamap;
    // The picture made as the match began (prepare_megamap_picture) serves
    // until the overlays' area changes, as a resized window changes it.
    const auto layout = current_megamap_layout();
    if (layout.width <= 0)
        return false;
    if (!megamap_terrain_fits(layout))
        build_megamap_terrain(layout);
    // The bars, across the battlefield around the picture.
    const int32_t battlefield_w = match_layout_.battlefield_width();
    const int32_t battlefield_h = match_layout_.battlefield_height();
    const int32_t picture_right = layout.left + layout.width;
    const int32_t picture_bottom = layout.top + layout.height;
    fill_hud_rect(0, 0, battlefield_w, layout.top, bar_color);
    fill_hud_rect(0, picture_bottom, battlefield_w, battlefield_h - picture_bottom, bar_color);
    fill_hud_rect(0, layout.top, layout.left, layout.height, bar_color);
    fill_hud_rect(
        picture_right, layout.top, battlefield_w - picture_right, layout.height, bar_color
    );
    // The map's layers are drawn on the picture in palette indices, each cut
    // to the picture: the terrain shaded by what the viewer has mapped and
    // sees, the shots, the icons and their rings, the orders while the
    // order-queue modifier is held and a drag box; then the picture goes onto
    // the battlefield's layer.
    const auto width = static_cast<std::size_t>(layout.width);
    state.picture.assign(width * static_cast<std::size_t>(layout.height), 0);
    oa::Surface picture{};
    picture.width = layout.width;
    picture.height = layout.height;
    picture.pitch = layout.width;
    picture.pixels = state.picture.data();
    picture.reserved_after_pixels = OA_SURFACE_RESERVED_AFTER_PIXELS_INIT;
    picture.reserved_before_origin = OA_SURFACE_RESERVED_BEFORE_ORIGIN_INIT;
    picture.clip = {0, 0, layout.width - 1, layout.height - 1};
    const auto put = [&](int32_t x, int32_t y, uint8_t color) {
        if (x >= 0 && y >= 0 && x < layout.width && y < layout.height)
            state.picture[static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x)] =
                color;
    };
    const uint8_t unexplored = game.ui_colors[wr::ui_color_unexplored];
    const auto& radar = radar_state_;
    const int grid_w = std::max(1, game.map_width / 2);
    const int grid_h = std::max(1, game.map_height / 2);
    const auto viewer_bit = static_cast<uint16_t>(1u << (match_view_player() & 0x1fu));
    // The sight cell's column under each column of the picture, the same for
    // every row.
    std::vector<std::size_t> column_cells(width);
    for (int32_t x = 0; x < layout.width; ++x) {
        const auto map_x =
            static_cast<int32_t>(static_cast<int64_t>(x) * layout.map_width / layout.width);
        column_cells[static_cast<std::size_t>(x)] =
            static_cast<std::size_t>(std::min(grid_w - 1, map_x / kSightCellPixels));
    }
    // A sight cell in full colour: mapped, and in sight.
    const auto cell_seen = [&](std::size_t cell) {
        return cell < radar.sight_bits.size() && (radar.sight_bits[cell] & viewer_bit) != 0 &&
               !(cell < radar.coverage.size() && radar.coverage[cell] == 0);
    };
    // Each row of the picture is shaded alone, so the rows are shared out in
    // bands on the drawing threads.
    const auto shade_row = [&](int32_t y) {
        const auto map_z =
            static_cast<int32_t>(static_cast<int64_t>(y) * layout.map_height / layout.height);
        const int gy = std::min(grid_h - 1, map_z / kSightCellPixels);
        const auto row_cell = static_cast<std::size_t>(gy) * static_cast<std::size_t>(grid_w);
        const uint8_t* terrain = state.terrain.data() + static_cast<std::size_t>(y) * width;
        uint8_t* out = state.picture.data() + static_cast<std::size_t>(y) * width;
        for (int32_t x = 0; x < layout.width; ++x) {
            const auto cell = row_cell + column_cells[static_cast<std::size_t>(x)];
            uint8_t color = terrain[x];
            if (cell < radar.sight_bits.size() && (radar.sight_bits[cell] & viewer_bit) == 0)
                color = unexplored;
            else if (cell < radar.coverage.size() && radar.coverage[cell] == 0)
                color = radar.gray_table[color];
            out[x] = color;
        }
    };
    namespace job_pool = oa::platform::job_pool;
    const auto in_bands = [&](const auto& each_row) {
        job_pool::run_bands(
            draw_pool_.get(),
            job_pool::bands_of_rows(static_cast<uint32_t>(layout.height), kShadedBandRows),
            [&](uint32_t band) {
                const auto first = static_cast<int32_t>(band * kShadedBandRows);
                const int32_t end =
                    std::min(layout.height, first + static_cast<int32_t>(kShadedBandRows));
                for (int32_t y = first; y < end; ++y)
                    each_row(y);
            }
        );
    };
    in_bands(shade_row);
    const auto viewer = match_view_player();
    const auto dot_of = [&](uint8_t owner) { return hud::player_dot_color(world, owner); };
    const auto icon_at = [&](const MegamapIcon& icon, int32_t cx, int32_t cy, auto&& pixel) {
        const int32_t left = cx - icon.width / 2, top = cy - icon.height / 2;
        for (int32_t y = 0; y < icon.height; ++y)
            for (int32_t x = 0; x < icon.width; ++x)
                if (const auto shown =
                        pixel(icon.pixels[static_cast<std::size_t>(y * icon.width + x)]))
                    put(left + x, top + y, *shown);
    };
    // Shots in flight that the viewer sees, under the icons.
    if (rules.shots && world.projectiles != nullptr) {
        const uint8_t shot_color = game.ui_colors[wr::ui_color_radar_marks];
        const auto count = std::min(
            game.projectile_count, static_cast<int32_t>(oa::world_projectile_capacity(&world))
        );
        for (int32_t index = 0; index < count; ++index) {
            const oa::Projectile& shot = world.projectiles[index];
            const auto* weapon = oa::world_weapon_def(&world, shot.def);
            if (weapon == nullptr)
                continue;
            const bool hidden = oa::sim::weapon_execution::silent_ownerless_shot(
                shot, *weapon, match_->rules_view().weapon(oa::oa_weapon_def_id(weapon))
            );
            const auto mark = hud::megamap_shot_mark(*weapon, hidden);
            if (mark == hud::ShotMark::none)
                continue;
            const int32_t map_x = shot.position.x >> 16;
            const int32_t lifted_z = (shot.position.z >> 16) - (shot.position.y >> 16) / 2;
            // The viewer's own shots and allies' show anywhere, others only
            // where the picture is in full colour.
            const bool allied = shot.owner_index == viewer ||
                                (viewer < OA_PLAYER_COUNT && shot.owner_index < OA_PLAYER_COUNT &&
                                 game.players[viewer].alliance[shot.owner_index] != 0);
            if (!allied) {
                if (map_x < 0 || lifted_z < 0)
                    continue;
                const auto cell = static_cast<std::size_t>(
                    std::min(grid_h - 1, lifted_z / kSightCellPixels) * grid_w +
                    std::min(grid_w - 1, map_x / kSightCellPixels)
                );
                if (!cell_seen(cell))
                    continue;
            }
            const auto at = hud::megamap_point(layout, map_x, lifted_z);
            const int32_t px = at[0] - layout.left, py = at[1] - layout.top;
            if (mark == hud::ShotMark::dot) {
                for (int32_t dy = -1; dy < 1; ++dy)
                    for (int32_t dx = -1; dx < 1; ++dx)
                        put(px + dx, py + dy, shot_color);
                continue;
            }
            const uint8_t dot = dot_of(shot.owner_index);
            if (!state.nuke.pixels.empty()) {
                const auto& options = state.config.options;
                icon_at(state.nuke, px, py, [&](uint8_t pixel) -> std::optional<uint8_t> {
                    if (pixel == options.transparent_color)
                        return std::nullopt;
                    return pixel == options.fill_color ? dot : pixel;
                });
            } else if (radar.sprites.weapon_logos != nullptr) {
                const auto* info =
                    oa::world_player_info(&world, oa::world_player(&world, shot.owner_index));
                oa::present::draw_sprite(
                    &picture,
                    oa::present::gaf_frame(radar.sprites.weapon_logos, info ? info->color : 0),
                    px,
                    py
                );
            }
        }
    }
    // The units the minimap shows, by their icons: first where each stands
    // and which one is under the pointer, then each drawn with its rings.
    // Where icons overlap, the pointer takes the unit listed first there,
    // whose icon the later ones cover.
    const bool full_radar = (game.console_flags & wr::console_flag_full_radar) != 0;
    const bool limited = (game.visibility_flags & wr::visibility_flags_radar_limited) != 0;
    const bool allied_display = ui_rules().allied_unit_display.enabled;
    const auto pointer_x = state.pointer_x;
    const auto pointer_y = state.pointer_y;
    const int32_t phase = game.radar_blink_flags;
    const bool order_modifier =
        modifier_role_active("order.queue-modifier") || virtual_shift(ModifierUse::order);
    std::vector<const oa::data::defs::CategoryMask*> masks;
    masks.reserve(state.entries.size());
    for (const auto& entry : state.entries)
        masks.push_back(entry.types);

    struct Shown {
        uint16_t slot{};
        const MegamapIcon* icon{};
        int32_t x{}; ///< the icon's centre on the battlefield layer
        int32_t y{};
    };

    std::vector<Shown> shown;
    state.hovered = 0;
    state.marks.clear();
    for (uint32_t slot = 0; slot < world.unit_slot_count; ++slot) {
        const oa::Unit& unit = world.units[slot];
        if (unit.type_index == 0)
            continue;
        const auto* owner = oa::world_unit_owner(&world, &unit);
        const bool own = allied_display ? owner != nullptr && viewer < sizeof owner->alliance &&
                                              owner->alliance[viewer] != 0
                                        : unit.owner_index == viewer;
        if (!full_radar && limited && (unit.flags & OA_UNIT_FLAG_RADAR_CONTACT) == 0 && !own)
            continue;
        bool visible = own;
        if (!visible) {
            try {
                visible = match_->unit_shown(viewer, unit.id);
            } catch (const std::exception&) {
                visible = false;
            }
        }
        // The icon stands on the footprint's centre, lifted by half the
        // unit's height as the battlefield draws it.
        const auto* def = oa::world_unit_def_of(&world, &unit);
        const auto at = hud::megamap_lifted_point(
            layout,
            (unit.position.x >> 16) - (def != nullptr ? def->footprint_x / 2 : 0),
            unit.position.y >> 16,
            (unit.position.z >> 16) - (def != nullptr ? def->footprint_z / 2 : 0)
        );
        std::size_t line = 0;
        const auto choice = hud::choose_icon(visible, unit.type_index, masks, line);
        const MegamapIcon& icon = choice == hud::IconChoice::category  ? state.entries[line].icon
                                  : choice == hud::IconChoice::unknown ? state.unknown
                                                                       : state.nothing;
        // The pointer is on an icon within a pixel of its drawn pixels; on a
        // missing picture's square, within that square.
        MegamapMark mark{unit.id, at[0] - 2, at[1] - 2, at[0] + 3, at[1] + 3};
        if (icon.drawn.any) {
            const int32_t left = at[0] - icon.width / 2, top = at[1] - icon.height / 2;
            mark = {
                unit.id,
                left + icon.drawn.left - 1,
                top + icon.drawn.top - 1,
                left + icon.drawn.right + 2,
                top + icon.drawn.bottom + 2
            };
        }
        state.marks.push_back(mark);
        if (state.hovered == 0 && pointer_x >= mark.left && pointer_x < mark.right &&
            pointer_y >= mark.top && pointer_y < mark.bottom)
            state.hovered = unit.id;
        shown.push_back({static_cast<uint16_t>(slot), &icon, at[0], at[1]});
    }

    // Shape cues' markers go beside the icons once the picture is on the layer.
    struct Marker {
        int32_t x{};
        int32_t y{};
        int seat{};
        uint8_t dot{};
    };

    std::vector<Marker> markers;
    const bool marked = oa::present::colour_vision::shape_cues_active();
    const int32_t show_range = game.panel_unit_id;
    const auto scaled = [&](int32_t radius) {
        return static_cast<int32_t>(static_cast<int64_t>(radius) * layout.width / layout.map_width);
    };
    for (const auto& one : shown) {
        const oa::Unit& unit = world.units[one.slot];
        const MegamapIcon& icon = *one.icon;
        const int32_t cx = one.x - layout.left, cy = one.y - layout.top;
        const bool hovered = unit.id == state.hovered;
        const bool selected = (unit.flags & OA_UNIT_FLAG_SELECTED) != 0;
        const uint8_t dot = dot_of(unit.owner_index);
        const int seat =
            unit.owner_index < OA_PLAYER_COUNT ? static_cast<int>(unit.owner_index) : -1;
        // A unit hit lately blinks with ui.megamap under-attack-flash.
        if (hud::megamap_icon_shown(unit, rules.under_attack_flash, phase)) {
            if (icon.pixels.empty()) {
                // A missing picture keeps its square. The marker sits beside it.
                for (int32_t y = -2; y <= 2; ++y)
                    for (int32_t x = -2; x <= 2; ++x)
                        put(cx + x, cy + y, dot);
            } else {
                icon_at(icon, cx, cy, [&](uint8_t pixel) {
                    return hud::icon_pixel(state.config.options, pixel, dot, selected, hovered);
                });
            }
        }
        if (marked && seat >= 0 && seat < OA_PLAYER_COUNT)
            markers.push_back(
                {icon.pixels.empty() ? one.x + 2 : one.x - icon.width / 2 + icon.width - 1,
                 one.y,
                 seat,
                 dot}
            );
        if (hovered && state.config.options.circle_hover) {
            const int32_t half_x = icon.width / 2, half_y = icon.height / 2;
            hud::draw_megamap_ring(
                picture,
                cx,
                cy,
                static_cast<int32_t>(
                    std::sqrt(static_cast<double>(half_x * half_x + half_y * half_y))
                ),
                state.config.options.hover_color,
                false,
                0
            );
        }
        const auto* owner = oa::world_unit_owner(&world, &unit);
        const bool allied =
            unit.owner_index == viewer ||
            (owner != nullptr && viewer < sizeof owner->alliance && owner->alliance[viewer] != 0);
        // The weapon ranges of the unit under the pointer and of the unit
        // whose ranges are shown (Game.panel_unit_id), each when allied to the
        // viewer, while the order-queue modifier is held; no other unit's.
        if (order_modifier && allied && (hovered || unit.id == show_range)) {
            std::array<hud::MegamapWeaponRing, 3> weapon_rings{};
            const auto count = hud::megamap_weapon_rings(world, unit, weapon_rings);
            for (uint32_t index = 0; index < count; ++index)
                hud::draw_megamap_ring(
                    picture,
                    cx,
                    cy,
                    scaled(weapon_rings[index].radius),
                    weapon_rings[index].color,
                    false,
                    0
                );
        }
        // The selection's sensor and anti-nuke rings.
        const auto* def = oa::world_unit_def_of(&world, &unit);
        if (selected && allied && def != nullptr) {
            std::array<hud::MegamapRing, hud::kMegamapRingLimit> rings{};
            const auto count = hud::megamap_rings(world, unit, *def, rules.ring_minimums, rings);
            for (uint32_t index = 0; index < count; ++index)
                hud::draw_megamap_ring(
                    picture,
                    cx,
                    cy,
                    scaled(rings[index].radius),
                    rings[index].color,
                    rings[index].dotted,
                    phase
                );
        }
    }
    // The orders of the local player's units while the order-queue modifier
    // is held, as the battlefield shows them.
    if (order_modifier)
        draw_megamap_orders(picture, layout);
    // A building armed shows where a press would place it.
    draw_megamap_build_site(picture, layout);
    // A drag box being drawn, in the radar's colour 15.
    const uint8_t box = game.ui_colors[kMegamapBoxColor];
    if (state.pressed && !state.ordered_on_press &&
        (std::abs(pointer_x - state.press_x) > kClickSlack ||
         std::abs(pointer_y - state.press_y) > kClickSlack)) {
        const auto clamp_x = [&](int32_t x) {
            return std::clamp(x - layout.left, 0, layout.width - 1);
        };
        const auto clamp_y = [&](int32_t y) {
            return std::clamp(y - layout.top, 0, layout.height - 1);
        };
        int32_t left = clamp_x(std::min(pointer_x, state.press_x));
        int32_t right = clamp_x(std::max(pointer_x, state.press_x));
        int32_t top = clamp_y(std::min(pointer_y, state.press_y));
        int32_t bottom = clamp_y(std::max(pointer_y, state.press_y));
        widen_thin_box(left, right, layout.width);
        widen_thin_box(top, bottom, layout.height);
        for (int32_t x = left; x <= right; ++x) {
            put(x, top, box);
            put(x, bottom, box);
        }
        for (int32_t y = top; y <= bottom; ++y) {
            put(left, y, box);
            put(right, y, box);
        }
    }
    // The picture onto the battlefield's layer, its rows cut to the layer.
    auto& target = paint_target();
    const int32_t first_x = std::max(0, -layout.left);
    const int32_t end_x = std::min(layout.width, static_cast<int32_t>(target.width) - layout.left);
    in_bands([&](int32_t y) {
        const int32_t py = layout.top + y;
        if (py < 0 || py >= static_cast<int32_t>(target.height) || first_x >= end_x)
            return;
        const uint8_t* from = state.picture.data() + static_cast<std::size_t>(y) * width;
        uint8_t* out = target.rgb.data() + (static_cast<std::size_t>(py) * target.width +
                                            static_cast<std::size_t>(layout.left + first_x)) *
                                               3U;
        for (int32_t x = first_x; x < end_x; ++x, out += 3) {
            const auto pal = static_cast<std::size_t>(from[x]) * 4U;
            out[0] = match_palette_[pal];
            out[1] = match_palette_[pal + 1];
            out[2] = match_palette_[pal + 2];
        }
    });
    if (!target.rgb.empty())
        for (const auto& marker : markers) {
            const auto ink = palette_rgb(marker.dot);
            oa::ui::hud::stamp_compact_marker(
                target.rgb.data(),
                static_cast<int32_t>(target.width),
                static_cast<int32_t>(target.height),
                marker.x + 1 + oa::ui::hud::kCompactMarkerCentre,
                marker.y,
                marker.seat,
                ink[0],
                ink[1],
                ink[2]
            );
        }
    // The bars and the map's rows, each cut to the layer, leave none of it
    // uncovered where the layer is the battlefield's size.
    return target.width == static_cast<uint32_t>(std::max(0, battlefield_w)) &&
           target.height == static_cast<uint32_t>(std::max(0, battlefield_h));
}

void Runtime::draw_megamap_orders(oa::Surface& picture, const oa::ui::hud::MegamapLayout& layout) {
    if (!match_)
        return;
    if (!cursors_loaded_)
        load_game_cursors();
    auto& world = match_->state();
    const auto& game = world.game;
    const uint8_t local = match_local_player_;
    // A frame of a cursor sequence drawn on the picture by its hot spot.
    const auto sprite = [&](uint8_t cursor, uint16_t frame_index, int32_t x, int32_t y) {
        const auto* sequence = cursor_sequence(cursor);
        if (sequence == nullptr || sequence->frames.empty())
            return;
        const auto* source = &sequence->frames[frame_index % sequence->frames.size()];
        auto found = overlay_sprite_frames_.find(source);
        if (found == overlay_sprite_frames_.end()) {
            auto rendered = oa::formats::gaf::render_normal(*source);
            if (!rendered.ok())
                return;
            found = overlay_sprite_frames_.emplace(source, std::move(*rendered.frame)).first;
        }
        const auto& frame = found->second;
        const int32_t left = x - frame.origin_x, top = y - frame.origin_y;
        for (int32_t row = 0; row < frame.height; ++row)
            for (int32_t column = 0; column < frame.width; ++column) {
                const auto at =
                    static_cast<std::size_t>(row) * frame.width + static_cast<std::size_t>(column);
                if (at >= frame.coverage.size() || frame.coverage[at] == 0 ||
                    frame.pixels[at] == frame.transparency_index)
                    continue;
                const int32_t px = left + column, py = top + row;
                if (px >= 0 && py >= 0 && px < picture.width && py < picture.height)
                    picture.pixels
                        [static_cast<std::size_t>(py) * picture.pitch +
                         static_cast<std::size_t>(px)] = frame.pixels[at];
            }
    };
    const auto rate_of = [&](uint8_t cursor) -> uint16_t {
        const auto* sequence = cursor_sequence(cursor);
        if (sequence == nullptr || sequence->frames.empty())
            return 1;
        return std::max<uint16_t>(1, sequence->frames.front().duration);
    };
    const auto frames_of = [&](uint8_t cursor) -> uint16_t {
        const auto* sequence = cursor_sequence(cursor);
        return sequence == nullptr ? uint16_t{0} : static_cast<uint16_t>(sequence->frames.size());
    };
    const auto line = [&](int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t color) {
        oa::present::draw_clipped_line(&picture, x0, y0, x1, y1, color);
    };
    const auto outline = [&](const hud::FootprintBox& box, uint8_t color) {
        line(box.left, box.top, box.right, box.top, color);
        line(box.left, box.bottom, box.right, box.bottom, color);
        line(box.left, box.top, box.left, box.bottom, color);
        line(box.right, box.top, box.right, box.bottom, color);
    };
    const auto unit_of = [&](uint32_t id) -> const oa::Unit* {
        return id != 0 ? oa::world_unit_at(&world, static_cast<uint16_t>(id)) : nullptr;
    };
    const auto allied_to_local = [&](const oa::Unit* unit) {
        if (unit == nullptr || unit->type_index == 0)
            return false;
        if (unit->owner_index == local)
            return true;
        const auto* owner = oa::world_unit_owner(&world, unit);
        return owner != nullptr && local < sizeof owner->alliance && owner->alliance[local] != 0;
    };
    const auto builder = [&](const oa::Unit* unit) {
        const auto* def = unit != nullptr ? oa::world_unit_def_of(&world, unit) : nullptr;
        return def != nullptr && def->build_ids != 0;
    };
    const oa::Unit* hovered = unit_of(megamap_.hovered);
    const oa::Unit* camera =
        game.follow_unit != 0
            ? oa::world_unit_at(&world, oa::oa_unit_slot_from_ref(game.follow_unit))
            : nullptr;
    const oa::Unit* show_range = unit_of(game.panel_unit_id);
    // An allied builder under the pointer, followed or whose ranges are shown
    // (Game.panel_unit_id) shows the build queues of the player's other units
    // and allies'.
    bool other_builders = false;
    for (const oa::Unit* unit : {camera, show_range, hovered})
        if (allied_to_local(unit) && builder(unit))
            other_builders = true;
    const int32_t tick = static_cast<int32_t>(game.tick);
    using View = oa::sim::match_runtime::Match::OrderRecordView;
    std::vector<View> records(kQueueRecordsFirstCapacity);
    const auto read_queue = [&](uint16_t unit) {
        std::size_t count = 0;
        for (;;) {
            count = match_->queue_records(unit, false, records.data(), records.size());
            if (count < records.size())
                break;
            records.resize(records.size() * 2);
        }
        return count;
    };
    const auto site_of = [&](const View& record) {
        const auto type = static_cast<uint16_t>(record.parameter_1);
        return type != 0 && type < world.unit_def_count ? &world.unit_defs[type] : nullptr;
    };
    std::vector<std::array<int32_t, 3>> marked_targets;
    std::vector<std::array<int32_t, 2>> own_sites;
    std::vector<hud::PathDot> dots;
    const uint8_t site_selected = game.ui_colors[hud::kUiColorSiteInnerSelected];
    const uint8_t site_other = game.ui_colors[hud::kUiColorSiteOuter];
    for (const auto& slot : match_->world().slots) {
        if (slot.unit_index == 0 || slot.unit == nullptr || slot.owner_index != local)
            continue;
        const oa::Unit& unit = world.units[slot.unit_index];
        if (!oa::unit_is_live_target(unit.flags))
            continue;
        const bool selected = (unit.flags & OA_UNIT_FLAG_SELECTED) != 0;
        const bool animated = &unit == hovered || &unit == camera || &unit == show_range;
        if (!animated && !selected && !other_builders)
            continue;
        const std::size_t count = read_queue(slot.unit_index);
        // Each order starts from the point the one before it ended on: the
        // unit's own place for the first, lifted by half its height.
        int32_t from_x = unit.position.x >> 16;
        int32_t from_z = (unit.position.z >> 16) - (unit.position.y >> 16) / 2;
        for (std::size_t index = 0; index < count; ++index) {
            const View& record = records[index];
            const auto& mission = hud::kMissionOverlays[record.kind];
            const auto path_to = [&](int32_t to_x, int32_t to_z) {
                if (!animated)
                    return;
                dots.clear();
                hud::megamap_path_dots(
                    layout,
                    from_x,
                    from_z,
                    to_x,
                    to_z,
                    tick - static_cast<int32_t>(record.issue_tick),
                    frames_of(kPathIconCursor),
                    rate_of(kPathIconCursor),
                    dots
                );
                for (const auto& dot : dots)
                    sprite(kPathIconCursor, dot.frame, dot.x, dot.y);
            };
            const int32_t point_x = record.point[0] >> 16;
            const int32_t point_height = record.point[1] >> 16;
            const int32_t point_z = record.point[2] >> 16;
            if ((mission.mask & hud::kOverlayBuildSite) != 0) {
                if (const auto* def = site_of(record)) {
                    own_sites.push_back({point_x, point_z});
                    outline(
                        hud::megamap_footprint(
                            layout,
                            point_x,
                            point_height,
                            point_z,
                            def->footprint_x,
                            def->footprint_z,
                            record.facing
                        ),
                        selected ? site_selected : site_other
                    );
                }
                path_to(point_x, point_z - point_height / 2);
                from_x = point_x;
                from_z = point_z - point_height / 2;
            }
            if ((mission.mask & (hud::kOverlayPath | hud::kOverlayTarget)) != 0) {
                // A target unit out of sight keeps the place it was last seen.
                std::array<int32_t, 3> target{point_x, point_z, point_height};
                if (const oa::Unit* victim = unit_of(record.target)) {
                    bool seen = false;
                    try {
                        seen = match_->unit_shown(local, victim->id);
                    } catch (const std::exception&) {
                        seen = false;
                    }
                    const bool latched = (record.flags & kOrderTargetSeenBit) != 0;
                    int16_t seen_x = record.seen_x, seen_z = record.seen_z;
                    if (seen || !latched) {
                        seen_x = static_cast<int16_t>(victim->position.x >> 16);
                        seen_z = static_cast<int16_t>(victim->position.z >> 16);
                        match_->note_order_target_seen(slot.unit_index, index, seen_x, seen_z);
                    }
                    target = {seen_x, seen_z, victim->position.y >> 16};
                }
                const int32_t lifted_z = target[1] - target[2] / 2;
                if (animated || selected) {
                    if (std::find(marked_targets.begin(), marked_targets.end(), target) ==
                        marked_targets.end()) {
                        marked_targets.push_back(target);
                        if (mission.indicator != 0) {
                            const auto at = hud::megamap_point(layout, target[0], lifted_z);
                            const uint16_t rate = rate_of(mission.indicator);
                            const uint16_t frames =
                                std::max<uint16_t>(1, frames_of(mission.indicator));
                            sprite(
                                mission.indicator,
                                static_cast<uint16_t>((std::max(0, tick) / (rate * 2)) % frames),
                                at[0] - layout.left,
                                at[1] - layout.top
                            );
                        }
                    }
                    if ((mission.mask & hud::kOverlayPath) != 0)
                        path_to(target[0], lifted_z);
                }
                from_x = target[0];
                from_z = lifted_z;
            }
            // The decloak distance of the unit under the pointer, followed or
            // shown, while it is cloaked.
            if ((mission.mask & hud::kOverlayRanges) != 0 && animated &&
                (unit.state_flags & OA_UNIT_STATE_CLOAKED) != 0) {
                const auto* def = oa::world_unit_def_of(&world, &unit);
                if (def != nullptr) {
                    const auto at = hud::megamap_lifted_point(
                        layout, unit.position.x >> 16, unit.position.y >> 16, unit.position.z >> 16
                    );
                    hud::draw_megamap_ring(
                        picture,
                        at[0] - layout.left,
                        at[1] - layout.top,
                        static_cast<int32_t>(
                            static_cast<float>(def->min_cloak_distance) *
                            (static_cast<float>(layout.width) /
                             static_cast<float>(layout.map_width))
                        ),
                        game.ui_colors[hud::kUiColorCloakRange],
                        false,
                        0
                    );
                }
            }
        }
    }
    if (!other_builders)
        return;
    // Allies' queued buildings, once each, under the player's own sites
    // unless the unit under the pointer is an ally's builder.
    const bool prefer_allied = hovered != nullptr && hovered->owner_index != local &&
                               allied_to_local(hovered) && builder(hovered);
    std::vector<std::array<int32_t, 5>> drawn;
    const auto allied_site = [&](uint16_t type, const auto& point, uint8_t facing) {
        const int32_t x = point[0] >> 16, height = point[1] >> 16, z = point[2] >> 16;
        if (type == 0 || type >= world.unit_def_count ||
            (!prefer_allied &&
             std::find(own_sites.begin(), own_sites.end(), std::array<int32_t, 2>{x, z}) !=
                 own_sites.end()))
            return;
        const std::array<int32_t, 5> key{x, z, height, type, facing & 3};
        if (std::find(drawn.begin(), drawn.end(), key) != drawn.end())
            return;
        drawn.push_back(key);
        const auto& def = world.unit_defs[type];
        outline(
            hud::megamap_footprint(layout, x, height, z, def.footprint_x, def.footprint_z, facing),
            kAlliedSiteColor
        );
    };
    for (const auto& slot : match_->world().slots) {
        if (slot.unit_index == 0 || slot.unit == nullptr || slot.owner_index == local)
            continue;
        const oa::Unit& unit = world.units[slot.unit_index];
        if (!allied_to_local(&unit) || !oa::unit_is_live_target(unit.flags))
            continue;
        const std::size_t count = read_queue(slot.unit_index);
        for (std::size_t index = 0; index < count; ++index) {
            const View& record = records[index];
            if ((hud::kMissionOverlays[record.kind].mask & hud::kOverlayBuildSite) != 0)
                allied_site(static_cast<uint16_t>(record.parameter_1), record.point, record.facing);
        }
    }
    // Those of allies on other machines (ui.allied-build-queues).
    for (const auto& site : allied_sites_)
        allied_site(
            site.type_index,
            std::array<int32_t, 3>{site.position.x, site.position.y, site.position.z},
            site.facing
        );
}

void Runtime::draw_megamap_build_site(
    oa::Surface& picture, const oa::ui::hud::MegamapLayout& layout
) {
    if (!match_ || match_command_ != MatchCommand::build || pending_build_type_ == 0)
        return;
    const auto& game = match_->state().game;
    const auto outline = [&](const PendingBuildSite& site) {
        // The site's sides are already turned with the building.
        const auto box = hud::megamap_footprint(
            layout,
            site.world[0] >> 16,
            site.world[1] >> 16,
            site.world[2] >> 16,
            site.footprint_x,
            site.footprint_z,
            0
        );
        const uint8_t color =
            game.ui_colors[site.legal ? kBuildSiteClearColor : kBuildSiteRefusedColor];
        oa::present::draw_clipped_line(&picture, box.left, box.top, box.right, box.top, color);
        oa::present::draw_clipped_line(
            &picture, box.left, box.bottom, box.right, box.bottom, color
        );
        oa::present::draw_clipped_line(&picture, box.left, box.top, box.left, box.bottom, color);
        oa::present::draw_clipped_line(&picture, box.right, box.top, box.right, box.bottom, color);
    };
    if ((build_tool_.drawing_line || build_tool_.ring) && !build_tool_.layout.slots.empty()) {
        for (const auto& slot : build_tool_.layout.slots)
            if (const auto placed =
                    pending_build_site({int32_t{slot.x} << 16, 0, int32_t{slot.z} << 16}))
                outline(*placed);
        return;
    }
    const auto ground = megamap_ground(
        static_cast<float>(match_layout_.left + megamap_.pointer_x),
        static_cast<float>(match_layout_.top + megamap_.pointer_y)
    );
    if (!ground)
        return;
    if (const auto site = pending_build_site(*ground))
        outline(*site);
}

bool Runtime::megamap_pointer(const SDL_Event& event, float x, float y) {
    // A page opened over the match, such as the save page, takes the pointer
    // in its own pixels.
    if (screen_ != Screen::match || !megamap_open_ || !megamap_on())
        return false;
    auto& state = megamap_;
    const int32_t px = static_cast<int32_t>(x) - match_layout_.left;
    const int32_t py = static_cast<int32_t>(y) - match_layout_.top;
    if (event.type == SDL_EVENT_MOUSE_MOTION) {
        state.pointer_x = px;
        state.pointer_y = py;
        return state.pressed;
    }
    // Presses are taken in the overlays' area, where the map is drawn, as
    // the battlefield would take them: not on a touch control, a placed part
    // of the HUD or a button of a panel over the battlefield, such as the
    // exit menu's, and while the in-game menu or another panel holds the
    // match, only a right press beside the menu. The release of a press
    // taken is taken wherever it lands, and any other in the area off a
    // button.
    const auto area = overlay_area();
    const bool in_area = x >= static_cast<float>(area.x) && y >= static_cast<float>(area.y) &&
                         x < static_cast<float>(area.x + area.width) &&
                         y < static_cast<float>(area.y + area.height) && !placed_hud_covers(x, y) &&
                         !hovered_;
    const uint8_t select_button = match_select_button();
    const uint8_t command_button = match_command_button();
    const bool held_by_panel =
        event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && match_paused_ && !megamap_beside_team_menu() &&
        !(event.button.button == command_button && right_press_beside_menu(x, y));
    if ((!in_area || held_by_panel) && !(state.pressed && event.type == SDL_EVENT_MOUSE_BUTTON_UP))
        return false;
    auto& world = match_->state();
    world.game.local_player_index = match_local_player_;
    state.pointer_x = px;
    state.pointer_y = py;
    // The icon under the button is the one drawn there, though no frame has
    // drawn the pointer there yet, as for a finger's tap.
    state.hovered = state.unit_at(px, py);
    // The press's buttons and modifiers, which queueing() reads, as the
    // battlefield's.
    record_pointer_event(event);
    const auto ground = [&] { return megamap_ground(x, y); };
    const auto* const under =
        state.hovered != 0 ? oa::world_unit_at(&world, state.hovered) : nullptr;
    const bool own = under != nullptr && under->owner_index == match_local_player_;
    // Select type on one of the viewer's units selects every unit of its
    // type. Megamap jump closes the megamap and centres the view on the
    // place pressed; where both are on one press, the viewer's units keep
    // Select type. Each answers on the button the player gave it.
    const auto type_or_jump = [&] {
        const int32_t clicks = select_type_clicks(event.button);
        if (own && clicks >= 2 && clicks % 2 == 0) {
            const auto type = under->type_index;
            drop_shown_unit();
            select_units_matching([&](const oa::sim::unit_spawn::Slot& slot) {
                return slot.unit && slot.unit->type_index == type;
            });
            state.pressed = false;
            return true;
        }
        // The third press of a quick run starts a new pair.
        SDL_MouseButtonEvent press = event.button;
        press.clicks = press.clicks % 2 == 0 ? 2 : 1;
        if (pointer_role_press("megamap.jump", press) < 0)
            return false;
        const auto point = hud::megamap_map_point(state.layout, px, py);
        set_megamap_open(false);
        if (point)
            set_camera_position(
                (*point)[0] - visible_map_width() / 2, (*point)[1] - visible_map_height() / 2, 0
            );
        state.pressed = false;
        return true;
    };
    if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button != select_button &&
        type_or_jump())
        return true;
    const bool separate = !pressed_without_mouse(event.button) && separate_left_click_orders();
    if (event.button.button == command_button && command_button != select_button) {
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
            megamap_right_press(state.hovered, ground(), separate);
        return true;
    }
    if (event.button.button != select_button)
        return true;
    const bool shift = (input_modifiers(ModifierUse::selection) & SDL_KMOD_SHIFT) != 0;
    if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        // With a command armed and units selected the press gives it, a
        // building armed is placed by the press, and its release does
        // nothing; no box is drawn while a command is armed. The second press
        // of a double-click gives it again, but not with Shift, where it
        // would take back the order the first press queued there.
        state.ordered_on_press = false;
        const bool doubled = event.button.clicks >= 2 && event.button.clicks % 2 == 0;
        if (match_command_ != MatchCommand::none && has_local_selection()) {
            // The line and ring build tools take a building's press first, as
            // on the battlefield.
            const bool laid = match_command_ == MatchCommand::build && build_tool_click(x, y);
            if (!laid && !(doubled && shift))
                megamap_click(state.hovered, ground());
            state.pressed = true;
            state.ordered_on_press = true;
            state.press_x = px;
            state.press_y = py;
            return true;
        }
        if (type_or_jump())
            return true;
        // Neither answered: a double-click on another player's unit does not
        // select it, and one on ground or an own unit is an ordinary press.
        if (doubled && state.hovered != 0 && !own) {
            state.pressed = false;
            return true;
        }
        state.pressed = true;
        state.press_x = px;
        state.press_y = py;
        return true;
    }
    if (event.type != SDL_EVENT_MOUSE_BUTTON_UP || !state.pressed)
        return true;
    state.pressed = false;
    if (std::exchange(state.ordered_on_press, false))
        return true;
    const bool dragged =
        std::abs(px - state.press_x) > kClickSlack || std::abs(py - state.press_y) > kClickSlack;
    if (!dragged || match_command_ != MatchCommand::none) {
        megamap_click(state.hovered, ground(), separate);
        return true;
    }
    // A box selects the viewer's units in it, added to the selection with
    // Shift; the box is held within the picture, and one a pixel thin is
    // widened by a pixel. A unit is in it when its lifted point is, as the
    // megamap draws it.
    if (!shift)
        clear_local_selection();
    // A box drops the unit whose ranges are shown, even one that changes
    // nothing.
    drop_shown_unit();
    const auto& layout = state.layout;
    const auto clamp_x = [&](int32_t x) {
        return std::clamp(x, layout.left, layout.left + layout.width - 1) - layout.left;
    };
    const auto clamp_y = [&](int32_t y) {
        return std::clamp(y, layout.top, layout.top + layout.height - 1) - layout.top;
    };
    int32_t left = clamp_x(std::min(px, state.press_x));
    int32_t right = clamp_x(std::max(px, state.press_x));
    int32_t top = clamp_y(std::min(py, state.press_y));
    int32_t bottom = clamp_y(std::max(py, state.press_y));
    widen_thin_box(left, right, layout.width);
    widen_thin_box(top, bottom, layout.height);
    for (auto& slot : match_->world().slots) {
        if (slot.unit_index == 0 || slot.unit == nullptr ||
            slot.owner_index != match_local_player_ || !match_->selectable(slot.unit_index))
            continue;
        const auto& record = world.units[slot.unit_index];
        const auto at = hud::megamap_lifted_point(
            layout, record.position.x >> 16, record.position.y >> 16, record.position.z >> 16
        );
        const int32_t across = at[0] - layout.left, down = at[1] - layout.top;
        if (across >= left && across <= right && down >= top && down <= bottom)
            slot.unit->flags |= OA_UNIT_FLAG_SELECTED;
    }
    // W, B and Y held as the box is let go keep only weapon units, builders
    // or factories (ui.selection-shortcuts), as on the battlefield.
    selection_shortcut_drag_filter();
    selected_match_unit_ = 0;
    adopt_selected_units();
    // A box that leaves nothing selected drops the selection, and the unit
    // info panel closes with it, as on the battlefield.
    if (!has_local_selection())
        close_unit_info();
    return true;
}

std::optional<oa::sim::ground_orders::Point> Runtime::megamap_ground(float x, float y) const {
    if (!match_)
        return std::nullopt;
    // The ground point whose lifted place is under the pointer, so that a
    // point on a hill is the hill's.
    hud::GroundHeights heights{};
    heights.user = match_.get();
    heights.height = [](void* user, int32_t map_x, int32_t map_z) {
        auto& match = *static_cast<oa::sim::match_runtime::Match*>(user);
        return match.map_height(
            static_cast<uint32_t>(std::max(0, map_x)) << 16,
            static_cast<uint32_t>(std::max(0, map_z)) << 16
        );
    };
    const auto point = hud::megamap_ground_point(
        megamap_.layout,
        static_cast<int32_t>(x) - match_layout_.left,
        static_cast<int32_t>(y) - match_layout_.top,
        heights
    );
    if (!point)
        return std::nullopt;
    return oa::sim::ground_orders::Point{point->x << 16, point->height << 16, point->z << 16};
}

uint16_t Runtime::megamap_unit_at(float x, float y) const {
    return megamap_.unit_at(
        static_cast<int32_t>(x) - match_layout_.left, static_cast<int32_t>(y) - match_layout_.top
    );
}

uint8_t Runtime::megamap_cursor_at(float x, float y) {
    const auto cursor = pick_map_cursor(megamap_unit_at(x, y), megamap_ground(x, y));
    // No feature is under the pointer on the megamap, so the unit panel
    // names none there (pick_cursor_unit).
    if (match_)
        match_->state().game.cursor_feature = oa::sim::spatial_state::no_feature;
    return cursor;
}

void Runtime::megamap_click(
    uint16_t target, const std::optional<oa::sim::ground_orders::Point>& ground, bool select_only
) {
    namespace input = oa::sim::gameplay_input;
    if (match_command_ == MatchCommand::build) {
        if (ground)
            place_pending_build_at(*ground);
        return;
    }
    if (match_command_ == MatchCommand::patrol) {
        std::ignore = issue_map_orders(ground, target);
        return;
    }
    // An armed MOVE on open ground, or on a unit whose cursor takes no click,
    // moves the selection to the ground there and ends; on a unit, the cursor
    // decides first, as on the battlefield.
    const bool move = match_command_ == MatchCommand::move;
    const auto move_to_ground = [&] {
        if (!ground)
            return;
        issue_selection_move(*ground, target, queueing());
        finish_issued_command();
    };
    if (move && target == 0) {
        move_to_ground();
        return;
    }
    auto& world = match_->state();
    const auto cursor = static_cast<input::OrderCursor>(pick_map_cursor(target, ground));
    const auto command = input::pointer_command(world.game);
    // Over a unit no selected transport can take, the click is spent, as on
    // the battlefield.
    if (!select_only && no_transport_takes(command, target))
        return;
    const auto action =
        select_only ? input::ClickAction::select_unit : input::click_action(world, command, cursor);
    switch (action) {
    case input::ClickAction::none:
        if (move)
            move_to_ground();
        return;
    case input::ClickAction::select_unit: {
        // The unit is selected in place of the others, or with Shift flipped
        // in or out of the selection, as on the battlefield.
        const bool toggle = (input_modifiers(ModifierUse::selection) & SDL_KMOD_SHIFT) != 0;
        if (!toggle)
            clear_local_selection();
        drop_shown_unit();
        auto& slot = match_->world().slots[target];
        if (target != 0 && slot.unit != nullptr && slot.owner_index == match_local_player_ &&
            match_->selectable(target)) {
            slot.unit->flags ^= OA_UNIT_FLAG_SELECTED;
            if (!toggle)
                selected_match_unit_ = target;
        }
        adopt_selected_units();
        return;
    }
    case input::ClickAction::clear_selection:
        // The unit info panel closes with the selection, as on the
        // battlefield.
        clear_local_selection();
        drop_shown_unit();
        close_unit_info();
        apply_match_hud_for_selection();
        return;
    case input::ClickAction::issue_command:
        break;
    }
    if (target == 0 && !ground)
        return;
    const auto issued = issue_selection_orders(command, target, ground, queueing());
    if (!issued.empty())
        status_ = std::string(issued);
    // An armed MOVE ends with the click whether or not it gave an order;
    // another command that gave none stays armed.
    if (!issued.empty() || move)
        finish_issued_command();
}

void Runtime::megamap_right_press(
    uint16_t target, const std::optional<oa::sim::ground_orders::Point>& ground, bool command
) {
    namespace input = oa::sim::gameplay_input;
    auto& world = match_->state();
    std::ignore = pick_map_cursor(target, ground);
    switch (command ? input::RightPress::default_order : input::right_press(world.game)) {
    case input::RightPress::cancel_command:
        reset_match_command();
        pending_build_type_ = 0;
        input::set_pointer_command(world.game, input::OrderCommand::default_order);
        return;
    case input::RightPress::mouse_look:
    case input::RightPress::clear_selection:
        // The megamap has no view to look round: Control drops the selection
        // too. The unit info panel closes with it, and beside the in-game
        // menu the menu closes and the match it held runs again, as on the
        // battlefield.
        clear_local_selection();
        drop_shown_unit();
        close_unit_info();
        if (match_paused_)
            resume_match_pause();
        else
            apply_match_hud_for_selection();
        return;
    case input::RightPress::default_order:
        break;
    case input::RightPress::none:
        return;
    }
    if (target == 0 && !ground)
        return;
    const auto issued =
        issue_selection_orders(input::OrderCommand::default_order, target, ground, queueing());
    if (!issued.empty())
        status_ = std::string(issued);
}

void Runtime::megamap_wheel_zoom_changed() {
    // The megamap the player opened stays open: its toggle answers whatever
    // the setting is. Only the minimap's picture follows the setting.
    const auto& rules = ui_rules().megamap;
    if (!rules.enabled || !rules.enhanced_minimap || radar_state_.surfaces.picture == nullptr)
        return;
    enhance_radar_picture();
    radar_state_.reset_sight = true;
}

void Runtime::enhance_radar_picture() {
    if (!match_ || !selected_tnt_ || !ui_rules().megamap.enabled ||
        !ui_rules().megamap.enhanced_minimap)
        return;
    auto* picture = radar_state_.surfaces.picture;
    const auto& game = match_->state().game;
    if (picture == nullptr || picture->pixels == nullptr || game.map_pixel_width <= 0 ||
        game.map_pixel_height <= 0)
        return;
    // The game's own picture, kept as the radar drew it, comes back while the
    // wheel zooms the battlefield in place of opening the megamap.
    auto& kept = radar_state_.game_picture;
    const auto size =
        static_cast<std::size_t>(picture->pitch) * static_cast<std::size_t>(picture->height);
    if (kept.empty())
        kept.assign(picture->pixels, picture->pixels + size);
    if (!megamap_takes_wheel()) {
        if (kept.size() == size)
            std::copy(kept.begin(), kept.end(), picture->pixels);
        return;
    }
    const auto& map = *selected_tnt_;
    hud::TerrainSource source{};
    int32_t source_w = game.map_pixel_width, source_h = game.map_pixel_height;

    struct Minimap {
        const uint8_t* pixels;
        int32_t stride;
    } minimap{nullptr, 0};

    if (map.minimap.has_value() && map.minimap->width > 0 && map.minimap->height > 0 &&
        map.minimap->palette_indices.size() >=
            static_cast<std::size_t>(map.minimap->width) * map.minimap->height) {
        // The map file's own minimap, as far as it shows the map.
        minimap = {map.minimap->palette_indices.data(), static_cast<int32_t>(map.minimap->width)};
        source_w = 2 * game.radar_width;
        source_h = 2 * game.radar_height;
        source.user = &minimap;
        source.pixel = [](void* user, int32_t x, int32_t z) {
            const auto& from = *static_cast<const Minimap*>(user);
            return from.pixels
                [static_cast<std::size_t>(z) * static_cast<std::size_t>(from.stride) +
                 static_cast<std::size_t>(x)];
        };
    } else {
        source.user = this;
        source.pixel = [](void* user, int32_t x, int32_t z) {
            return static_cast<const Runtime*>(user)->map_terrain_pixel(x, z);
        };
    }
    // With its errors shared out the picture keeps to the colours the map
    // file's own minimap uses, so that none the map lacks shows up in it.
    const auto dither = oa::ui::megamap::terrain_dither(
        ui_rules().megamap.dither, ui_rules().megamap.dither_diffusion
    );
    std::optional<hud::PerceptualPalette> colours;
    if (dither == hud::TerrainDither::diffused && minimap.pixels != nullptr)
        colours = hud::perceptual_palette(match_palette_, map.minimap->palette_indices);
    const auto pixels = hud::downscale_terrain(
        source,
        source_w,
        source_h,
        picture->width,
        picture->height,
        match_palette_,
        dither,
        colours ? &*colours : nullptr
    );
    if (pixels.empty())
        return;
    for (int32_t y = 0; y < picture->height; ++y)
        std::memcpy(
            picture->pixels + y * picture->pitch,
            pixels.data() + static_cast<std::size_t>(y) * picture->width,
            static_cast<std::size_t>(picture->width)
        );
}

} // namespace oa::app
