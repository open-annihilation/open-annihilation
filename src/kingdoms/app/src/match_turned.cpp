// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A battle's turned view: when it is drawn, what it is drawn from, and what
// happens when it cannot be.

#include "match_turned.hpp"
#include "match_setup.hpp"

#include "oa/base/fnv1a.hpp"
#include "oa/kingdoms/data/defs_units/categories.hpp"
#include "oa/kingdoms/present/live.hpp"
#include "oa/present/shader_packs/unit_shading.hpp"
#include "oa/sim/sight.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <limits>
#include <optional>
#include <ostream>
#include <string>
#include <utility>

namespace oa::kingdoms::app {

void fill_sight(
    const KingdomsGame& game,
    const KingdomsMatchSettings& rules,
    std::span<const uint16_t> words,
    std::span<const uint8_t> bytes,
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
    const auto rows = down - rows_above;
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

/// Has the live renderer's picture made of the frame just walked.
///
/// @param[in,out] state the match
/// @param[in,out] picture takes the picture
/// @param[out] reason why it was not drawn
/// @return LiveStop::none when it was, or when the card scene draws the view
oa::app::LiveStop draw_walked(Setup& state, GroundPicture& picture, std::string& reason) {
    auto& turned = picture.turned;
    turned.drawn = false;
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
    const auto* camera = state.camera->turned_camera();
    turned.from_above = camera == nullptr;
    std::optional<oa::app::LiveCamera> above;
    if (turned.from_above) {
        if (state.camera->zoom() <= state.shaders_refused_zoom || live->shades == nullptr ||
            software.profile == nullptr || software.profile->terrain == nullptr)
            return oa::app::LiveStop::none;
        // The corner the card scene draws from (MatchSoftware::draw_on_card).
        const auto& recorded = software.world.view;
        const auto corner = software.aim ? std::pair(
                                               recorded.camera_x - software.aim->beside.x,
                                               recorded.camera_y - software.aim->beside.y
                                           )
                                         : std::pair(state.game.view_x, state.game.view_y);
        above = state.camera->above(*live, *software.profile->terrain, corner);
        if (!above || !live->shades(live->context, software.world, types))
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
    fill_sight(game, state.rules, state.sight_words, bytes, state.turned_sight);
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
    view.supersample = picture.supersample;
    view.name = "kingdoms";
    view.types = &types;
    turned.width = view.width;
    turned.height = view.height;
    turned.pixels.resize(
        static_cast<std::size_t>(view.width) * static_cast<std::size_t>(view.height)
    );
    if (!turned.from_above)
        turned.log.starts();
    const auto stop = live->draw(live->context, view, turned.pixels, turned.counts, reason);
    turned.drawn = stop == oa::app::LiveStop::none;
    if (turned.drawn && !turned.from_above)
        turned.log.ends();
    return stop;
}

} // namespace

bool turns_on_card(GroundPicture& picture) {
    const auto* live = live_table(&picture);
    if (live == nullptr)
        return false;
    auto& card = picture.card;
    return live->ready(live->context, card.host != nullptr ? card.host(card.context) : nullptr);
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

bool draw_turned_view(Setup& state, GroundPicture& picture) {
    std::string reason;
    const auto stop = draw_walked(state, picture, reason);
    if (stop == oa::app::LiveStop::none) {
        if (picture.turned.drawn && !picture.turned.from_above && state.camera->keep_turned())
            state.told_view_kept = false;
        return true;
    }
    if (picture.turned.from_above) {
        state.shaders_refused_zoom = stop == oa::app::LiveStop::room
                                         ? state.camera->zoom()
                                         : std::numeric_limits<float>::infinity();
        *state.report << "A graphics pack's shaders could not draw the view from above (" << reason
                      << ").\n";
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

std::string draw_full_turn(Setup& state, GroundPicture& picture, float zoom, std::ostream& out) {
    constexpr std::array pitches{0.0F, -38.0F, 17.0F};
    constexpr int step = 15;
    constexpr int circle = 360;
    const auto units = place_every_type(state);
    std::size_t frames = 0;
    std::size_t still = 0;
    const auto draw_at = [&](float yaw, float pitch) {
        if (!state.camera->turn_for_check(yaw, pitch, zoom))
            return false;
        const float scale = state.camera->zoom();
        // As a battle that is paused draws its next frame.
        state.hooks.list_units(&state);
        state.hooks.refresh_desktop(&state, 1, 1);
        const bool shown = draw_turned_view(state, picture) && picture.turned.drawn;
        ++frames;
        // The transform the picture was built from, beside the angle's own.
        const auto* drawn = state.camera->turned_camera();
        oa::app::renderer_live_camera::Matrix asked{};
        if (!shown || drawn == nullptr || drawn->view.zoom != scale ||
            !oa::app::renderer_live_camera::projection({yaw, pitch, true}, drawn->view, asked) ||
            drawn->projection != asked)
            ++still;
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
    return {};
}

} // namespace match_calls

LiveBattle::~LiveBattle() {
    if (const auto* live = match_calls::live_table(ground))
        live->forget(live->context);
}

} // namespace oa::kingdoms::app
