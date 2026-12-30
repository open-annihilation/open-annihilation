// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Loading a match: its loading screen, the calls the match still waits for, and
// the digest of the unit pool.

#include "match_setup.hpp"

#include "load_clock.hpp"

#include "oa/base/bytes.hpp"
#include "oa/base/sha256.hpp"
#include "oa/data/mission_bind.hpp"
#include "oa/kingdoms/audio/music/tracks.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/media/video/player.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/sim/core/remote.hpp"
#include "oa/kingdoms/sim/core/session.hpp"
#include "oa/kingdoms/sim/core/tick.hpp"
#include "oa/kingdoms/sim/scenario/map_script.hpp"
#include "oa/kingdoms/sim/scenario/scenario_script.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"

#include <cstddef>
#include <cstdint>
#include <exception>
#include <ostream>
#include <span>
#include <string>

namespace oa::kingdoms::app {

namespace {

/// Reports remaining dependencies separately from the first failed operation.
std::string pending_start(const Setup& setup) {
    std::string result;
    for (const auto name : tick::not_implemented_routines()) {
        result += ' ';
        result += name;
    }
    if (!setup.status.hooks.mark_units)
        result += " net_mark_units_to_draw";
    if (!setup.radar_images.ready())
        result += " radar_renderer";
    if (!setup.load.grid_hooks.fill_build_picture)
        result += " open_seat_picture";
    if (!setup.sight.make_object || !setup.sight.arm_object || !setup.sight.finish_object)
        result += " sight_refresh";
    if (setup.script.kind != scenario::MapScriptKind::plain && !setup.walk_state.events)
        result += " scripted_map_unit_events";
    if (!setup.scripts.hooks.geometry)
        result += " load_unit_geometry";
    if (!setup.scripts.hooks.build_object)
        result += " render_build_unit_object_state";
    if (!setup.scripts.hooks.host)
        result += " unit_script_host";
    if (!setup.shot_env.calls.run_script)
        result += " SetMaxReloadTime";
    if (!setup.load.script_hooks.owner.set_view)
        result += " set_view";
    return result;
}

} // namespace

namespace match_calls {

std::string pending_tick(const Setup& state, tick::ReplayOutput output) {
    const auto& hooks = state.hooks;
    std::string result;
    const auto& walk = state.walk;
    if (!walk.record_at || !walk.start_wind_change || !walk.key_held || !walk.world.activity.send ||
        !walk.world.orders || !walk.world.flyers)
        result += " unit_walk";
    if (!walk.step_weapons)
        result += " step_weapons";
    if (!walk.step_emitter)
        result += " step_unit_emitter";
    if (!walk.world.motion.navigator_step || !walk.world.motion.navigator_query)
        result += " navigator";
    if (!hooks.destroy_fixed)
        result += " expire_effect_nodes";
    if (!hooks.tick_map_features)
        result += " tick_map_features";
    if (!hooks.prune_effects)
        result += " prune_effects";
    if (!hooks.step_smoke)
        result += " step_smoke";
    if (!hooks.list_units)
        result += " list_playfield_units";
    if (output == tick::ReplayOutput::simulation && state.game.movie_index <= 0)
        return result;
    const auto& frame = state.battle.hooks;
    ui::hud::HudSize native{};
    ui::hud::reset_hud_size(native);
    const bool fillers = state.window_width > static_cast<int32_t>(native.width) ||
                         state.window_height > static_cast<int32_t>(native.height);
    if (!hooks.refresh_desktop || !frame.feature || !frame.model || !frame.visible ||
        !state.world_effects.manager || !frame.effects || !state.battle.sight.effects ||
        !frame.input || !frame.key || !frame.ghost || !state.terrain_hooks.shroud_device.draw ||
        (fillers && (!frame.panel || !state.panel_layout || !state.game.fx_black_texture)))
        result += " refresh_ingame_desktop";
    if (!state.scene.draw)
        result += " ui_hud_draw_overlay_scene";
    return result;
}

void poll_network_loading(Setup& setup) {
    if (!setup.room)
        return;
    if (!setup.room->poll_load(&setup, send_roster)) {
        setup.load_failure = "network load acknowledgement";
        return;
    }
    // The simulation cannot unwind through a loading service. Keep servicing
    // acknowledgements if the screen fails while waiting for the other players.
    if (setup.load_failure.empty()) {
        try {
            setup.show_loading();
        } catch (const std::exception& error) {
            *setup.report << "Loading screen: " << error.what() << '\n';
            setup.load_failure = "network loading screen";
        }
    }
}

std::string ui_start_match_loading(Setup& setup, std::ostream& out) {
    auto& game = setup.game;
    video::CampaignMovieHooks movies{};
    movies.context = &setup;
    movies.mode = [](void* owner, oa_ref32) -> int32_t {
        return mission::campaign_kind(&match(owner).selected.header);
    };
    constexpr int32_t loading_phase = 1;
    // A chapter's launch began this phase and played its films before the
    // loading screen opened. A phase already begun plays none.
    if (setup.chapter)
        game.match_phase = loading_phase;
    video::video_play_named_movie(game, loading_phase, movies);
    music::music_stop_stream(setup.player, {});
    music::music_shuffle_numbers(setup.player, nullptr, setup.runtime_seed);
    begin_load(game, setup.info, setup.roster, display_clock(setup));
    if (setup.chapter)
        out << "Loading: " << setup.chapter->player << ", " << setup.rules.unit_modulus
            << " units per seat\n";
    else {
        out << "Loading: ";
        for (const auto& player : game.players)
            if (player.occupied)
                out << (player.index ? " / " : "") << player.name;
        out << ", acknowledgements ";
        for (const auto& player : game.players)
            if (player.occupied)
                out << (player.index ? "," : "") << game.loaded_ack[player.index];
        out << ", gate " << +game.loaded_gate << '\n';
    }
    // The stamp is still clear. A display that has already run sends 0% on
    // this pass, before the load writes a percentage.
    poll_network_loading(setup);
    if (!setup.load_failure.empty())
        return std::string(setup.load_failure);
    tick::sim_time_match_load(game, setup.clock, 0, setup.start, setup.hooks);
    if (setup.room && !setup.room->close_load_screen() && setup.load_failure.empty())
        setup.load_failure = "CREATOR_WENT_AWAY";
    if (game.plot_load_percent == 100)
        out << "Terrain loaded: " << setup.terrain.tile_set.count << " sections, "
            << setup.terrain.plots.size() << " plots, " << setup.terrain.sight_words.size()
            << " sight words.\n";
    if (setup.ground.set.ramp && setup.ground.set.gray)
        out << "Terrain file: " << setup.selected.strings[1] << ", " << setup.terrain.texels.size()
            << " graphic cells, " << setup.selected.kingdom << " palette, "
            << setup.ground.tables.gray.size() << " grey entries.\n";
    const auto& flames = setup.spray.flames;
    out << "Mission load: " << +game.load_percent << "%, " << setup.textures.archives.size()
        << " texture archives, " << setup.feature_file_count << " feature files, "
        << setup.smoke.cap << " smoke slots, " << setup.splash.list.cap
        << " splash slots, damage flames " << flames.small.count << '/' << flames.medium.count
        << '/' << flames.large.count << ", " << setup.explosions.count
        << " explosion classes, gate " << +game.loaded_gate << ".\n";
    if (!setup.load_failure.empty()) {
        out << "Stopped at " << setup.load_failure << ".\n";
        auto pending = pending_start(setup);
        if (pending.empty())
            pending = " " + std::string(setup.load_failure);
        return pending;
    }
    if (!(game.loaded_gate & tick::loaded_gate_open_bit))
        return " loaded_gate";
    music::music_stop_stream(setup.player, {});
    if (game.music_track[0][0]) {
        music::music_shuffle_track_list(setup.player, game, setup.runtime_seed);
    } else {
        if (game.periodic_seat >= OA_KINGDOMS_PLAYER_COUNT)
            return " music_seat";
        const auto side = player_info(&setup, game.players[game.periodic_seat].player_info)->side;
        if (side >= game.side_count)
            return " side_music";
        const auto* tracks = reinterpret_cast<const uint8_t*>(game.sides[side].musictracks);
        music::music_shuffle_numbers(setup.player, tracks, setup.runtime_seed);
    }
    const auto pending = pending_start(setup);
    if (!pending.empty())
        return pending;
    setup.impact_seed = setup.runtime_seed;
    if (setup.resume_loaded)
        setup.script.holder.loaded = 1;
    setup.sound_device->battle(setup.player);
    constexpr int32_t ready_phase = 2;
    video::video_play_named_movie(game, ready_phase, movies);
    sim::core::session::PhaseHooks phase{};
    phase.context = &setup;
    phase.session_kind = [](void* owner, oa_ref32) {
        return static_cast<uint32_t>(mission::campaign_kind(&match(owner).selected.header));
    };
    phase.alliance_rebuild = [](void* owner, uint32_t*) {
        auto& state = match(owner);
        sim::core::remote::sim_rebuild_alliance_rows(state.game, state.load.allies);
    };
    phase.set_phase = [](void* owner, int32_t value) {
        video::video_play_named_movie(match(owner).game, value, {});
    };
    sim::core::session::sim_set_match_phase_3(game, phase);
    out << "Match phase: " << game.match_phase << '\n';
    const auto& script = setup.load.script_hooks.owner;
    switch (setup.script.kind) {
    case scenario::MapScriptKind::plain:
        map_script::place_match_starts(
            setup.script.holder, game, setup.rules, setup.clock.generator, script
        );
        break;
    case scenario::MapScriptKind::cob:
        map_script::sim_script_map_start(setup.script.holder, game, script);
        if (!setup.load_failure.empty())
            return " " + std::string(setup.load_failure);
        break;
    case scenario::MapScriptKind::scenario:
        start_scenario(setup);
        break;
    default:
        return " map_start";
    }
    return {};
}

void word(sha::Hasher& hash, uint32_t value) {
    uint8_t bytes[sizeof(value)];
    oa::base::bytes::store_le32(bytes, value);
    sha::update(hash, bytes);
}

void hash_pool(sha::Hasher& hash, const Setup& setup) {
    for (const auto& seat : setup.game.players) {
        word(hash, seat.index);
        word(hash, seat.occupied);
        word(hash, seat.status);
        word(hash, seat.units_begin);
        word(hash, seat.units_end);
    }
    for (const auto& slot :
         std::span(setup.slots).first(static_cast<size_t>(setup.env.unit_count))) {
        word(hash, slot.slot_index);
        word(hash, slot.seat);
        word(hash, slot.seat_byte);
        word(hash, slot.flags);
    }
}

} // namespace match_calls

} // namespace oa::kingdoms::app
