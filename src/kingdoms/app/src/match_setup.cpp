// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The match's own storage: allocating the game, opening the match over it,
// releasing what it holds, and the rules a match starts with.

#include "match_setup.hpp"

#include "recording_keyframes.hpp"
#include "match_state.hpp"
#include "prepare_seat.hpp"
#include "skirmish.hpp"

#include "oa/audio/mixer.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/audio/sound/channels.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/data/defs_effects.hpp"
#include "oa/kingdoms/data/defs_sounds.hpp"
#include "oa/kingdoms/media/video/display.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/present/effects/world_effects.hpp"
#include "oa/kingdoms/sim/core/pool.hpp"
#include "oa/kingdoms/sim/map/minimap.hpp"
#include "oa/kingdoms/sim/map/paths.hpp"
#include "oa/kingdoms/sim/scenario/scenario_script.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/kingdoms/ui/hud/radar_setup.hpp"

#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iterator>

namespace oa::kingdoms::app {

namespace {

KingdomsGame& allocate_match(MatchState& setup) {
    sim::map::TailStore store{setup.storage.data(), static_cast<uint32_t>(setup.storage.size())};

    struct Seats {
        KingdomsPlayerInfo* info;
        oa_ref32 next;
    } seats{setup.info, 0};

    const sim::map::MatchAllocHooks hooks{
        .context = &seats,
        .build_labels =
            [](void*, oa_ref32& date, oa_ref32& time) {
                date = 1;
                time = std::size(build_labels);
            },
        .prepare_seat =
            [](void* context, KingdomsPlayer& seat) {
                auto& records = *static_cast<Seats*>(context);
                const auto slot = records.next++;
                prepare_seat(seat, records.info[slot], slot + 1);
            }
    };
    return *sim::map::sim_alloc_game_object(store, {.seconds = elapsed}, setup.snapshots, hooks);
}

} // namespace

namespace match_calls {

double elapsed(void*) {
    using Clock = std::chrono::steady_clock;
    static const auto origin = Clock::now();
    return std::chrono::duration<double>(Clock::now() - origin).count();
}

Setup::Setup(AssetStore& store, MatchState& state)
    : artwork(store), info(state.info), game(state.game), snapshots(state.snapshots),
      selected(state.selected), env(state.env), roster(state.roster), delivery(state.delivery),
      reports(state.reports) {
    end.lists.enabled = 1;
    reset_skirmish_interface(options);
    commands.state.interface_options = &options;
    commands.state.visual = &visual;
    speed = std::bit_cast<sim::core::commands::GameSpeed>(options);
    video::video_set_time_scale(display, normal_clock_scale, timers, {.seconds = elapsed});
}

void release_build_preview(Setup& setup, oa_ref32 model) {
    if (model != setup.selection.machine)
        records::not_implemented("build preview reference");
    setup.env.calls.release_script_machine(&setup, model);
    setup.selection.machine = 0;
}

Setup::~Setup() {
    if (recorder)
        recorder->finish(game.sim_tick);
    if (selection.machine)
        release_build_preview(*this, selection.machine);
    for (auto& layer : shot_layers)
        software->backend.release_surface(layer->picture.texture);
    if (env.units) {
        // After the score panel opens, the last unit messages still take the
        // desktop text lock. A local battle has no network chat panel.
        ui::hud::Desktop desktop{game, slots, hot, definitions};
        desktop.hooks.context = battle.hooks.context;
        desktop.hooks.gui_lock = battle.hooks.text_lock;
        desktop.hooks.enter = [](void* context, oa_ref32 lock) {
            (void)display_match(context).battle.hooks.enter(context, lock);
        };
        desktop.hooks.leave = battle.hooks.leave;
        desktop.hooks.find_panel = [](void*, const char*, const char*) {
            return ui::hud::DesktopPanel{};
        };
        const ui::console::CommandDesktop lent(commands.state, desktop);
        pool::sim_free_unit_pool(env, announcements.death);
    }
    if (battle_map &&
        (battle_map->picture_surface || battle_map->mapped_surface || battle_map->final_surface ||
         battle_map->mapped_texture || battle_map->final_texture))
        ui::hud::release_radar_pictures(*battle_map, radar_images.setup());
    for (int32_t i = 0; i < terrain.tile_set.count; ++i) {
        auto handle = sections[static_cast<std::size_t>(i)].texture;
        software->backend.release_surface(handle);
    }
    effects::render_clear_effects_on_leave(world_sprites);
    effects::render_free_explosion_classes(explosions);
    data::defs_sounds::reset(&sounds);
    if (sound_device && game.sound_count)
        audio::sound::audio_free_sound_handles(
            game,
            {.context = sound_device, .free_sample = [](void* context, oa_ref32 sample) {
                 oa::audio::mixer_release_sample(static_cast<GameSound*>(context)->mixer, sample);
             }}
        );
    data::defs_effects::reset(&spray.flames);
    scenario::sim_close_map_script(script, load.script_hooks);
}

Setup& match(void* context) {
    return *static_cast<Setup*>(context);
}

Setup& display_match(void* context) {
    return match(static_cast<MatchSoftware*>(context)->owner);
}

} // namespace match_calls

MatchState::MatchState() : game(allocate_match(*this)) {
    selected.header = {skirmish_kind};
    game.mission = 1;
    game.mission_end = 1;
}

SkirmishMatch::SkirmishMatch() : rules(settings) {
}

const KingdomsMatchSettings& skirmish_settings() noexcept {
    return settings;
}

} // namespace oa::kingdoms::app
