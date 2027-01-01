// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A battle's turned view: when it is drawn, what it is drawn from, and what
// happens when it cannot be.

#include "match_turned.hpp"
#include "flash_strength.hpp"
#include "match_photo.hpp"
#include "match_sea.hpp"
#include "match_setup.hpp"
#include "recording_keyframes.hpp"
#include "unit_markers.hpp"

#include "oa/base/fnv1a.hpp"
#include "oa/kingdoms/data/defs_units/categories.hpp"
#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/kingdoms/present/live.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/ui/hud/radar.hpp"
#include "oa/kingdoms/ui/hud/radar_frame.hpp"
#include "oa/present/drawing/radar.hpp"
#include "oa/present/live_camera.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/shader_packs/unit_shading.hpp"
#include "oa/sim/script_vm.hpp"
#include "oa/sim/sight.hpp"

#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <optional>
#include <ostream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

namespace {

/// Tells whether the map can be cut below the last row the view from above
/// shows: every row of the ground lies past it all across the map, or nowhere.
/// Among hills a cut would leave their backs standing beyond a black gap.
///
/// @param game the match, for the map's size and the rows shown
/// @param plots the map's cells
bool ends_level(const KingdomsGame& game, std::span<const sim::map::MapPlot> plots) {
    constexpr int32_t cell = 16;
    const auto past = [&](const sim::map::MapPlot& plot, int32_t row) {
        return 2 * row * cell - plot.height > 2 * game.screen_div_y;
    };
    for (int32_t row = std::max(0, game.screen_div_y / cell); row < game.map_tiles_y; ++row) {
        const auto* first = sim::map::map_plot_cell(game, plots, 0, row);
        if (first == nullptr)
            return false;
        const auto across = std::span(first, static_cast<std::size_t>(game.map_tiles_x));
        const bool beyond = past(*first, row);
        if (std::ranges::any_of(across, [&](const auto& plot) {
                return past(plot, row) != beyond;
            }))
            return false;
    }
    return true;
}

} // namespace

void fill_sight(
    const KingdomsGame& game,
    const KingdomsMatchSettings& rules,
    std::span<const uint16_t> words,
    std::span<const uint8_t> bytes,
    std::span<const sim::map::MapPlot> plots,
    TurnedSight& sight
) {
    // Rows of the shroud above the map's own first row of pixels.
    constexpr std::size_t rows_above = 2;
    const auto across = static_cast<std::size_t>(std::max(0, game.map_tiles_x / 2));
    const auto down = static_cast<std::size_t>(std::max(0, game.map_tiles_y / 2));
    sight.view = {};
    sight.coverage.clear();
    if (down <= rows_above || words.size() < across * down)
        return;
    // The view from above never shows the map's last rows of pixels, and a map
    // may have paint there that belongs to nothing.
    const auto shown = static_cast<std::size_t>(std::max(0, game.screen_div_y)) /
                       oa::present::scene::fog_tile_pixels;
    const auto rows =
        ends_level(game, plots) ? std::min(down - rows_above, shown) : down - rows_above;
    const auto& seat = game.players[game.periodic_seat];
    const auto pitch = static_cast<std::size_t>(seat.los_pitch);
    sight.coverage.resize(across * rows);
    for (std::size_t row = 0; row < rows; ++row) {
        const auto from = (row + rows_above) * pitch;
        if (from >= bytes.size())
            break;
        const auto count = std::min({across, pitch, bytes.size() - from});
        std::ranges::copy(
            bytes.subspan(from, count),
            sight.coverage.begin() + static_cast<std::ptrdiff_t>(row * across)
        );
    }
    sight.view.coverage = sight.coverage;
    sight.view.player_bits = words.subspan(across * rows_above, across * rows);
    sight.view.width = static_cast<int32_t>(across);
    sight.view.height = static_cast<int32_t>(rows);
    sight.view.mapped_bits = static_cast<uint16_t>(oa::sim::sight::seat_bit(game.periodic_seat));
    sight.view.line_of_sight = rules.los_on != 0;
    sight.view.mapping = true;
}

namespace match_calls {

/// Tells whether a water row the player can see is above 0.
bool sea_asked(const Setup& state) {
    if (!state.camera)
        return false;
    const auto& chosen = state.camera->settings();
    return chosen.water_ripples > 0 || chosen.coastal_waves > 0 || chosen.underwater_shimmer > 0 ||
           chosen.naval_reflections > 0;
}

namespace {

/// Returns the table that draws the turned view, or null where there is none.
const oa::app::LivePictureHooks* live_table(const GroundPicture* picture) {
    if (picture == nullptr || picture->choice == nullptr || picture->choice->live.draw == nullptr)
        return nullptr;
    return &picture->choice->live;
}

/// Says what a type of the match is, for a graphics pack's unit shader.
oa::present::shader_packs::TypeFacts type_facts(const void* context, uint32_t type) {
    const auto& unit = static_cast<const Setup*>(context)->types.units.at(type);
    const auto& name = unit.def.unitname;
    return {
        oa::present::shader_packs::name_number(unit.assets.side),
        oa::present::shader_packs::name_number({name, strnlen(name, sizeof(name))}),
        unit.def.max_damage
    };
}

/// Tells whether a type of the match is in the category a shader names.
bool type_tagged(const void* context, uint32_t type, const char* tag) {
    const auto& setup = *static_cast<const Setup*>(context);
    data::defs_units::CategoryLookup lookup{setup.types, setup.active_types.categories};
    const auto names = lookup.names();
    const auto* mask = names.category(names.context, tag);
    constexpr uint32_t word_bits = 32;
    return mask != nullptr && type / word_bits < mask->size() &&
           ((*mask)[type / word_bits] >> (type % word_bits) & 1U) != 0;
}

/// Applies Explosion flash to the frame about to be drawn. Full keeps the
/// white mix the picture is baked with. Reduced mixes half as much. Off draws
/// no flash: a lit picture is not drawn as an ordinary sprite either.
///
/// @param[in,out] frame the frame the match just walked
/// @param chosen the player's Explosion flash
void lay_explosion_flash(
    oa::present::scene::Frame& frame, oa::ui::engine_settings::ExplosionFlash chosen
) {
    namespace scene = oa::present::scene;
    if (chosen == oa::ui::engine_settings::ExplosionFlash::off) {
        for (const auto& draw : frame.draws)
            if (draw.kind == scene::DrawKind::lit_sprite && draw.index < frame.sprites.size())
                frame.sprites[draw.index].frame = nullptr;
        std::erase_if(frame.draws, [](const scene::Draw& draw) {
            return draw.kind == scene::DrawKind::lit_sprite;
        });
        return;
    }
    frame.flash_strength = flash_strength_of(chosen);
}

/// The Explosion flash this frame shows: the player's, or the profile's when it
/// is lower (ui.explosion-flash).
///
/// @param state the match drawn, with its camera
/// @return the level to draw
[[nodiscard]] oa::ui::engine_settings::ExplosionFlash explosion_flash_shown(const Setup& state) {
    return oa::ui::engine_settings::explosion_flash_drawn(
        state.view_hacks, state.camera->explosion_flash()
    );
}

/// Reads one slot's posed pieces and the rate each is turning, without writing the match.
void read_piece_samples(void* context, uint32_t slot, std::vector<PieceSample>& out) {
    out.clear();
    auto& state = *static_cast<Setup*>(context);
    if (slot >= state.slots.size())
        return;
    const KingdomsUnit& unit = state.slots[slot];
    if (unit.script_machine == 0 || unit.script_machine > state.models.size())
        return;
    const auto& model = state.models[unit.script_machine - 1];
    if (!model.state)
        return;
    const oa::sim::script_vm::Vm* machine = nullptr;
    const auto& scripts = state.walk_state.scripts.slots;
    if (unit.script != 0 && unit.script <= scripts.size() && scripts[unit.script - 1].owner)
        machine = &scripts[unit.script - 1].owner->machine;
    const auto& pieces = model.state->pieces;
    out.resize(pieces.size());
    for (std::size_t index = 0; index < pieces.size(); ++index) {
        const auto& piece = pieces[index];
        PieceSample& sample = out[index];
        sample.centre_x = piece.centre.x;
        sample.centre_y = piece.centre.y;
        sample.centre_z = piece.centre.z;
        sample.xy = piece.bank;
        sample.xz = piece.heading;
        sample.yz = piece.pitch;
        if (machine == nullptr)
            continue;
        const auto speeds = machine->turn_speeds(static_cast<uint32_t>(index));
        sample.speed_yz = speeds[0];
        sample.speed_xz = speeds[1];
        sample.speed_xy = speeds[2];
    }
}

/// Asks for what photo mode adds to a turned picture, and for the piece of a
/// larger photo it is drawing.
///
/// @param photo the open visit
/// @param[in,out] view the picture, whose size is the whole photo's
void ask_for_photo(const PhotoScene& photo, oa::app::LiveView& view) {
    view.photo.blur = photo.blur;
    view.photo.haze = photo.haze;
    view.photo.focus = photo.focus;
    if (!photo.piece)
        return;
    view.photo.left = photo.piece->left;
    view.photo.top = photo.piece->top;
    view.photo.whole_width = std::exchange(view.width, photo.piece->width);
    view.photo.whole_height = std::exchange(view.height, photo.piece->height);
    view.photo.follows = photo.piece->follows;
}

/// What of the view from above the card scene cannot draw.
struct AskedFromAbove {
    bool pack{}; ///< a graphics pack may shade it
    bool sea{};  ///< a water row is above 0
    bool rows{}; ///< another row is not at Kingdoms' default

    [[nodiscard]] bool any() const noexcept { return pack || sea || rows; }
};

/// Finds what the view from above asks of the live picture at its zoom.
AskedFromAbove asked_from_above(const Setup& state, const oa::app::LivePictureHooks& live) {
    const auto& camera = *state.camera;
    const float zoom = camera.zoom();
    const bool shaded = zoom > state.shaders_refused_zoom;
    return {
        .pack = live.shades != nullptr && shaded,
        .sea = sea_asked(state) && zoom > state.water_refused_zoom,
        .rows = shaded &&
                oa::app::rows_need_live_picture({
                    camera.new_unit_shadows(),
                    explosion_flash_shown(state) != oa::ui::engine_settings::ExplosionFlash::full,
                    camera.weapon_lighting() != 0,
                    camera.heat_distortion() != 0,
                    camera.smooth_fog(),
                    camera.unit_marker_pixels(zoom) != 0.0F,
                    camera.lighter_far_units(),
                })
    };
}

/// Has the live renderer's picture made of the frame just walked.
///
/// @param[in,out] state the match
/// @param[in,out] picture takes the picture
/// @param[out] reason why it was not drawn
/// @return LiveStop::none when it was, or when the card scene draws the view
/// The colour each player's units show as dots: the one the minimap gives them.
/// A player whose blip is missing keeps the team's own shade, which ends the list.
std::vector<std::array<uint8_t, 3>> marker_colours(Setup& state) {
    namespace vision = oa::present::colour_vision;
    std::vector<std::array<uint8_t, 3>> colours;
    match_minimap_dots(state);
    const auto& palette = state.effect_colours.colours;
    for (const auto& player : state.game.players) {
        const auto* info = player.player_info ? player_info(&state, player.player_info) : nullptr;
        const auto colour = info != nullptr ? info->colour : static_cast<uint8_t>(colours.size());
        const auto index = vision::active_mode() == vision::Mode::off
                               ? state.radar_images.dot_index(colour)
                               : std::optional(vision::player_dot(colour));
        if (!index)
            break;
        const std::size_t at = std::size_t{*index} * 4;
        colours.push_back({palette[at], palette[at + 1], palette[at + 2]});
    }
    return colours;
}

oa::app::LiveStop draw_walked(Setup& state, GroundPicture& picture, std::string& reason) {
    if (state.software)
        show_between_ticks(
            *state.software,
            state.slots,
            state.game.sim_tick,
            state.game.unit_array_begin,
            read_piece_samples,
            &state
        );
    auto& turned = picture.turned;
    turned.drawn = false;
    turned.pack_shaded = false;
    const auto* live = live_table(&picture);
    if (live == nullptr || !state.camera)
        return oa::app::LiveStop::none;
    auto& software = *state.software;
    const oa::present::shader_packs::TypeSource types{
        &state,
        state.types.units.data(),
        picture.match,
        static_cast<uint32_t>(state.types.units.size()),
        type_facts,
        type_tagged
    };
    // The turned camera was prepared at the tick. Between ticks it moves with
    // the corner the frame shows, so a unit in that view does not slide backward.
    if (state.software->profile != nullptr && state.software->profile->terrain != nullptr &&
        state.camera->turned() && state.software->smooth && state.software->between < 0x10000)
        state.camera->show_moved(
            *live, *state.software->profile->terrain, shown_corner_shift(*state.software)
        );
    const auto* camera = state.camera->turned_camera();
    turned.from_above = camera == nullptr;
    std::optional<oa::app::LiveCamera> above;
    if (turned.from_above) {
        // A chosen row, a graphics pack that shades this view or a water row
        // above 0 is drawn by the live picture from above, which is what the
        // card scene cannot draw. With every row at Kingdoms' default and no
        // pack, the card scene draws this view.
        const auto [pack, sea, rows] = asked_from_above(state, *live);
        if ((!pack && !sea && !rows) || software.profile == nullptr ||
            software.profile->terrain == nullptr)
            return oa::app::LiveStop::none;
        // The corner the card scene draws from (MatchSoftware::draw_on_card).
        // Between ticks the recorded corner is part of the way across; otherwise
        // the match's own corner stays, so a picture on the tick does not move.
        const auto& recorded = software.world.view;
        constexpr uint32_t whole = 0x10000;
        const bool between = software.smooth && software.between < whole;
        const auto corner = software.aim ? std::pair(
                                               recorded.camera_x - software.aim->beside.x,
                                               recorded.camera_y - software.aim->beside.y
                                           )
                            : between    ? std::pair(recorded.camera_x, recorded.camera_y)
                                         : std::pair(state.game.view_x, state.game.view_y);
        above = state.camera->above(*live, *software.profile->terrain, corner);
        if (!above)
            return oa::app::LiveStop::none;
        turned.pack_shaded = pack && live->shades(live->context, software.world, types);
        if (!turned.pack_shaded && !sea && !rows)
            return oa::app::LiveStop::none;
        camera = &*above;
    }
    // A check has the first turned frame fail, as a driver would.
    if (picture.choice->fail_card && !std::exchange(state.turn_failed_as_asked, true)) {
        reason = "failed as asked";
        return oa::app::LiveStop::failed;
    }
    auto& game = state.game;
    const auto& bytes = state.los.at(game.periodic_seat);
    fill_sight(game, state.rules, state.sight_words, bytes, state.env.plots, state.turned_sight);
    const auto& area = state.camera->screen_area();
    oa::app::LiveView view{};
    view.frame = &software.world;
    view.profile = software.profile;
    view.match = picture.match;
    view.camera = *camera;
    view.zoom = turned.zoom = state.camera->zoom();
    view.width = area.x2 - area.x1 + 1;
    view.height = area.y2 - area.y1 + 1;
    view.sight = state.turned_sight.view;
    view.tick = game.sim_tick;
    // The card scene lays no shadow of a pack's sun, and a unit with a shader
    // that comes into view from above changes nothing else of the picture.
    view.sun_shadows = !turned.from_above && state.camera->sun_shadows();
    view.new_unit_shadows = state.camera->new_unit_shadows();
    view.weapon_lighting = state.camera->weapon_lighting();
    view.heat_distortion = state.camera->heat_distortion();
    view.smooth_fog = state.camera->smooth_fog();
    view.unit_marker_pixels = state.camera->unit_marker_pixels(view.zoom);
    view.lighter_far_units = state.camera->lighter_far_units();
    view.supersample = picture.supersample;
    view.name = "kingdoms";
    // From above, every picture keeps its tiles whole, as the card's own does.
    view.follows_player = !turned.from_above && !state.photo;
    view.pack_effects = true;
    view.types = &types;
    lay_explosion_flash(software.world, explosion_flash_shown(state));
    std::vector<uint32_t> selected;
    for (const auto& unit : state.slots)
        if ((unit.flags & sim::orders::k_order_selected) != 0)
            selected.push_back(unit.slot_index);
    const auto dots = marker_colours(state);
    view.marker_colours = dots;
    lay_unit_markers(software.world, view.sight, view.unit_marker_pixels, view.zoom, selected);
    const auto& chosen = state.camera->settings();
    auto& sea = view.water;
    sea.ripples = static_cast<float>(chosen.water_ripples) / 100.0F;
    sea.coastal_waves = static_cast<float>(chosen.coastal_waves) / 100.0F;
    sea.shimmer = static_cast<float>(chosen.underwater_shimmer) / 100.0F;
    sea.reflections = static_cast<float>(chosen.naval_reflections) / 100.0F;
    sea.lava = state.selected.lava_world != 0;
    sea.swallows_shots = state.selected.no_sea_level_trigger != 0;
    sea.palette = state.sea_palette;
    if (state.sea_map && software.profile != nullptr && software.profile->terrain != nullptr &&
        lay_sea_ground(*state.sea_map, *software.profile->terrain))
        sea.map = state.sea_map.get();
    freshen_sea_stirs(state.sea_stirs, game.sim_tick);
    sea.stirs = state.sea_stirs;
    if (state.photo && !turned.from_above)
        ask_for_photo(*state.photo, view);
    turned.width = view.width;
    turned.height = view.height;
    turned.pixels.resize(
        static_cast<std::size_t>(view.width) * static_cast<std::size_t>(view.height)
    );
    if (!turned.from_above)
        turned.log.starts();
    const auto stop = live->draw(live->context, view, turned.pixels, turned.counts, reason);
    turned.drawn = stop == oa::app::LiveStop::none;
    if (turned.drawn)
        stamp_turned_marks(
            state, turned.pixels, turned.width, turned.height, {view.photo.left, view.photo.top}
        );
    if (turned.drawn && !turned.from_above)
        turned.log.ends();
    return stop;
}

} // namespace

void hold_smooth_part(Setup& state, bool walked) {
    if (!state.software)
        return;
    const char* part = SDL_getenv("OA_KINGDOMS_SMOOTH_PART");
    if (part == nullptr)
        return;
    char* end = nullptr;
    const float value = std::strtof(part, &end);
    if (end == part)
        return;
    if (!walked) {
        if (state.snapshot_tick != 0 && state.sampled >= state.snapshot_tick)
            set_smooth_fraction(*state.software, value, true);
        return;
    }
    show_between_ticks(
        *state.software,
        state.slots,
        state.game.sim_tick,
        state.game.unit_array_begin,
        read_piece_samples,
        &state
    );
}

bool turns_on_card(GroundPicture& picture) {
    const auto* live = live_table(&picture);
    if (live == nullptr)
        return false;
    auto& card = picture.card;
    return live->ready(live->context, card.host != nullptr ? card.host(card.context) : nullptr);
}

bool follows_card(const Setup& state, const GroundPicture& picture) {
    if (picture.renderer() != oa::ui::engine_settings::Renderer::full_3d || !state.camera)
        return false;
    // The marks that stand in for colours are written into a picture in memory.
    if (oa::present::colour_vision::shape_cues_active())
        return false;
    const auto* live = live_table(&picture);
    return live != nullptr && (state.camera->turned() || asked_from_above(state, *live).any());
}

bool turned_place(Setup& state, const sim::map::CellPoint& point, present::core::PicturePoint& at) {
    return state.camera->screen_place(point, at);
}

void aim_turned_view(Setup& state, bool drawing) {
    if (!state.camera)
        return;
    if (drawing && state.picture && state.picture->choice && state.picture->choice->check_turned &&
        !state.picture->from_above && !state.presenting && state.sampled >= state.snapshot_tick)
        state.camera->turn_for_check();
    const auto* live = live_table(state.picture);
    const auto* profile = state.software ? state.software->profile : nullptr;
    if (live == nullptr || profile == nullptr || profile->terrain == nullptr ||
        !state.camera->turned())
        state.camera->forget_turned();
    else
        state.camera->prepare_turned(*live, *profile->terrain);
}

namespace {

/// Holds the panel's camera box to the pixels of its small map.
oa::present::drawing::RadarOutline cut_camera_box(const ui::hud::RadarPanel& panel) {
    const int32_t left = panel.x + panel.inset_x;
    const int32_t top = panel.y + panel.inset_y;
    const auto column = [&](int32_t x) { return std::clamp(x, left, left + panel.map_width - 1); };
    const auto row = [&](int32_t y) { return std::clamp(y, top, top + panel.map_height - 1); };
    const int32_t x1 = column(panel.camera_x);
    const int32_t y1 = row(panel.camera_y);
    const int32_t x2 = column(panel.camera_x + panel.camera_width);
    const int32_t y2 = row(panel.camera_y + panel.camera_height);
    return {.points = {{{x1, y1}, {x2, y1}, {x2, y2}, {x1, y2}}}, .count = 4};
}

} // namespace

std::optional<oa::present::drawing::RadarOutline> shown_radar_outline(const Setup& state) {
    if (!state.camera || !state.battle_map)
        return std::nullopt;
    const auto& panel = state.battle_map->blink.panel;
    const auto* camera = state.camera->turned_camera();
    if (camera == nullptr) {
        if (!state.camera->zoomed() || panel.map_width <= 0 || panel.map_height <= 0)
            return std::nullopt;
        return cut_camera_box(panel);
    }
    const auto& area = state.camera->screen_area();
    const auto map_columns = static_cast<int32_t>(state.game.screen_div_x);
    const auto map_rows = static_cast<int32_t>(state.game.screen_div_y);
    std::array<std::array<float, 2>, 4> corners{};
    if (panel.map_width <= 0 || panel.map_height <= 0 || map_columns <= 0 || map_rows <= 0 ||
        !oa::app::renderer_live_camera::ground_corners(
            camera->projection,
            static_cast<float>(area.x2 - area.x1 + 1),
            static_cast<float>(area.y2 - area.y1 + 1),
            camera->view.focus_y,
            corners
        ))
        return std::nullopt;
    return oa::present::drawing::radar_view_outline(
        corners,
        panel.map_width,
        panel.map_height,
        map_columns,
        map_rows,
        panel.x + panel.inset_x,
        panel.y + panel.inset_y
    );
}

bool draw_turned_view(Setup& state, GroundPicture& picture) {
    std::string reason;
    const auto stop = draw_walked(state, picture, reason);
    if (stop == oa::app::LiveStop::none) {
        if (picture.turned.drawn && !picture.turned.from_above && state.camera->keep_turned())
            state.told_view_kept = false;
        return true;
    }
    if (picture.turned.from_above) {
        const auto refused = stop == oa::app::LiveStop::room
                                 ? state.camera->zoom()
                                 : std::numeric_limits<float>::infinity();
        // A pack's shader that cannot draw refuses every zoom. A row's picture
        // that cannot draw refuses this zoom, and a nearer one may try again.
        const bool pack = picture.turned.pack_shaded;
        const bool water_on = sea_asked(state);
        if (water_on)
            state.water_refused_zoom = refused;
        if (pack || !water_on)
            state.shaders_refused_zoom = pack ? refused : state.camera->zoom();
        if (water_on) {
            if (!std::exchange(state.told_water_failed, true))
                *state.report << "The sea could not be drawn from above (" << reason << ").\n";
        } else if (pack) {
            *state.report << "A graphics pack's shaders could not draw the view from above ("
                          << reason << ").\n";
        } else {
            *state.report << "The view from above could not be drawn (" << reason << ").\n";
        }
        return true;
    }
    if (stop == oa::app::LiveStop::room && state.camera->return_to_drawn()) {
        if (!std::exchange(state.told_view_kept, true))
            *state.report << "3D view: " << reason << "; the view stays where it was last drawn.\n";
        return false;
    }
    state.camera->refuse_turn();
    if (!std::exchange(state.told_turn_failed, true))
        *state.report << present::live::refused_message << " (" << reason << ")\n";
    return true;
}

namespace {

/// Places one finished unit of every type of the match in a square about the
/// middle of the view, as many as the seat may have.
///
/// @return how many were placed
std::size_t place_every_type(Setup& state) {
    constexpr int32_t world = 1 << 16;
    constexpr int32_t spacing = 40;
    constexpr int32_t per_row = 16;
    const auto& area = state.camera->screen_area();
    auto& game = state.game;
    const int32_t left = game.view_x + (area.x2 - area.x1 - per_row * spacing) / 2;
    const int32_t top = game.view_y + (area.y2 - area.y1 - per_row * spacing) / 2;
    const auto standing = std::ranges::find_if(state.slots, [](const auto& unit) {
        return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0;
    });
    const int32_t height = standing == state.slots.end() ? 0 : standing->pos_y;
    int32_t at = 0;
    std::size_t placed = 0;
    for (int32_t type = 1; type < game.unit_def_count; ++type) {
        if ((state.env.defs[type].trait_flags & OA_KINGDOMS_TRAIT_ACCEPTED) == 0)
            continue;
        const int32_t x = std::clamp(left + at % per_row * spacing, spacing, game.map_pixels_x);
        const int32_t z = std::clamp(top + at / per_row * spacing, spacing, game.map_pixels_y);
        ++at;
        if (units::sim_place_unit(
                state.env,
                game.local_seat,
                static_cast<uint32_t>(type),
                x * world,
                height,
                z * world,
                1,
                1,
                0,
                0,
                0
            ) != nullptr)
            ++placed;
    }
    return placed;
}

} // namespace

namespace {

/// Tells whether the small map marks what the drawn battlefield shows.
///
/// A turned battlefield's corners are picked, and the ground found there lies on
/// the yellow frame. A zoomed view from above has the corners of the camera's
/// box. None of either frame is drawn beside or below the small map. The view
/// that lies pixel on pixel has the panel's own camera box.
///
/// @param state the match, whose battlefield is drawn
/// @param[in,out] corners counts the picked corners found on the frame
bool radar_marks_view(const Setup& state, std::size_t& corners) {
    const auto& game = state.game;
    const auto& panel = state.battle_map->blink.panel;
    const auto& camera = *state.camera;
    const auto box = ui::hud::radar_camera_box(game, panel);
    if (!camera.turned() && !camera.zoomed()) {
        return !state.software->radar_outline && panel.camera_x == box.x &&
               panel.camera_y == box.y && panel.camera_width == box.width &&
               panel.camera_height == box.height;
    }
    const auto& frame = state.software->frame;
    const auto yellow_at = [&](int32_t x, int32_t y) {
        constexpr uint16_t colours = 0x7fff;
        constexpr uint16_t yellow = 0x7fe0;
        return x >= 0 && y >= 0 && x < frame.width() && y < frame.height() &&
               (frame.pixels()[y * frame.stride() + x] & colours) == yellow;
    };
    const int32_t left = panel.x + panel.inset_x;
    const int32_t top = panel.y + panel.inset_y;
    constexpr int32_t beside = 40;
    constexpr int32_t below = 6;
    for (int32_t y = top; y < top + panel.map_height + below; ++y)
        for (int32_t x = left - beside; x <= left + panel.map_width; ++x)
            if ((x < left || x == left + panel.map_width || y >= top + panel.map_height) &&
                yellow_at(x, y))
                return false;
    if (!camera.turned()) {
        const auto column = [&](int32_t x) { return std::min(x, left + panel.map_width - 1); };
        const auto row = [&](int32_t y) { return std::min(y, top + panel.map_height - 1); };
        const int32_t right = column(box.x + box.width);
        const int32_t bottom = row(box.y + box.height);
        return yellow_at(box.x, box.y) && yellow_at(right, box.y) && yellow_at(right, bottom) &&
               yellow_at(box.x, bottom);
    }
    const auto& area = camera.screen_area();
    const auto* drawn = camera.turned_camera();
    if (drawn == nullptr)
        return false;
    for (const int32_t y : {area.y1, area.y2})
        for (const int32_t x : {area.x1, area.x2}) {
            const auto ground = camera.pick(static_cast<float>(x), static_cast<float>(y));
            // The frame lies on level ground at the height the view turns about.
            constexpr int32_t level = 8;
            if (!ground ||
                std::abs((ground->y >> 16) - static_cast<int32_t>(drawn->view.focus_y)) > level)
                continue;
            const auto at =
                ui::hud::ui_hud_project_radar_point(panel, game, {ground->x, ground->y, ground->z});
            // Ground past the map's edge is cut off the frame.
            if (at.x < left || at.x >= left + panel.map_width || at.y < top ||
                at.y >= top + panel.map_height)
                continue;
            constexpr int32_t near = 2;
            bool marked = false;
            for (int32_t row = at.y - near; row <= at.y + near; ++row)
                for (int32_t column = at.x - near; column <= at.x + near; ++column)
                    marked = marked || yellow_at(column, row);
            if (!marked)
                return false;
            ++corners;
        }
    return true;
}

} // namespace

std::string draw_full_turn(Setup& state, GroundPicture& picture, float zoom, std::ostream& out) {
    constexpr std::array pitches{0.0F, -38.0F, 17.0F};
    constexpr int step = 15;
    constexpr int circle = 360;
    const auto units = place_every_type(state);
    std::size_t frames = 0;
    std::size_t still = 0;
    std::size_t unmarked = 0;
    std::size_t corners = 0;
    const auto draw_at = [&](float yaw, float pitch) {
        if (!state.camera->turn_for_check(yaw, pitch, zoom))
            return false;
        const float drawn_zoom = state.camera->zoom();
        // As a battle that is paused draws its next frame.
        state.hooks.list_units(&state);
        state.hooks.refresh_desktop(&state, 1, 1);
        const bool shown = draw_turned_view(state, picture) && picture.turned.drawn;
        ++frames;
        // The transform the picture was built from, beside the angle's own.
        const auto* drawn = state.camera->turned_camera();
        oa::app::renderer_live_camera::Matrix asked{};
        if (!shown || drawn == nullptr || drawn->view.zoom != drawn_zoom ||
            !oa::app::renderer_live_camera::projection({yaw, pitch, true}, drawn->view, asked) ||
            drawn->projection != asked)
            ++still;
        if (!radar_marks_view(state, corners))
            ++unmarked;
        return true;
    };
    if (picture.camera_stops > 0) {
        const auto& repacks = picture.turned.counts.repacks;
        for (int stop = 0; stop < picture.camera_stops; ++stop) {
            for (int moving = oa::app::camera_stop_moves; moving-- != 0;) {
                const auto [yaw, pitch] = oa::app::camera_stop(stop, moving);
                if (!draw_at(yaw, pitch))
                    return "The view did not turn.";
            }
            const auto [yaw, pitch] = oa::app::camera_stop(stop);
            const uint64_t moved = repacks;
            for (int resting = 0; resting < oa::app::camera_stop_rests; ++resting)
                if (!draw_at(yaw, pitch))
                    return "The view did not turn.";
            uint64_t digest = oa::base::fnv1a::basis64;
            for (const uint32_t pixel : picture.turned.pixels)
                for (int shift = 0; shift < 32; shift += 8)
                    digest = oa::base::fnv1a::fold64(digest, static_cast<uint8_t>(pixel >> shift));
            out << "Camera stop " << stop << ": " << repacks - moved << " repacks, picture "
                << std::hex << digest << std::dec << ".\n";
        }
        out << "Camera stops: zoom " << state.camera->zoom() << ", " << units << " units, "
            << picture.camera_stops << " stops, " << repacks << " repacks, " << still
            << " not as asked.\n";
        return {};
    }
    for (const float pitch : pitches)
        for (int angle = step; angle <= circle; angle += step) {
            // Half a degree on, so that no frame asks for the view from above.
            const float yaw =
                static_cast<float>(angle < circle / 2 ? angle : angle - circle) + 0.5F;
            if (!draw_at(yaw, pitch))
                return "The view did not turn.";
        }
    out << "Full turn: zoom " << state.camera->zoom() << ", " << units << " units, " << frames
        << " frames, " << still << " not as asked.\n";
    // At the map's far corner from the furthest zoom in, a step a frame, turned
    // and then from above, and last pixel on pixel.
    constexpr std::array steps{0.01F, 0.3F, 0.5F, 0.7F, 1.4F, 1.0F};
    const auto to_far_corner = [&] {
        state.camera->set_position(
            static_cast<int32_t>(state.game.screen_div_x),
            static_cast<int32_t>(state.game.screen_div_y)
        );
    };
    to_far_corner();
    for (const float step_zoom : steps) {
        zoom = step_zoom;
        constexpr float yaw = 30.0F;
        if (!draw_at(yaw, pitches[1]))
            return "The view did not turn.";
    }
    // The check would turn a view that is not turned.
    picture.from_above = true;
    for (const float step_zoom : steps) {
        std::ignore = state.camera->turn_for_check(0, 0, step_zoom);
        to_far_corner();
        state.hooks.refresh_desktop(&state, 1, 1);
        ++frames;
        if (!radar_marks_view(state, corners))
            ++unmarked;
    }
    out << "Small map: " << frames << " frames, " << unmarked
        << " that mark other ground than the view shows, " << corners << " corners compared.\n";
    return {};
}

} // namespace match_calls

LiveBattle::~LiveBattle() {
    sentinel.clear();
    if (const auto* live = match_calls::live_table(ground))
        live->forget(live->context);
}

} // namespace oa::kingdoms::app
