// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The match's sounds: playing them at a place, by class or for a unit script,
// and the map features' events, values and scripts that raise them.

#include "match_setup.hpp"

#include "oa/formats/gaf.hpp"
#include "oa/kingdoms/audio/sound/channels.hpp"
#include "oa/kingdoms/audio/sound/playback.hpp"
#include "oa/kingdoms/audio/sound/world.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/data/defs_sounds.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/records/delivery.hpp"
#include "oa/kingdoms/netgame/records/session_records.hpp"
#include "oa/kingdoms/sim/features/events.hpp"
#include "oa/kingdoms/sim/features/scatter.hpp"
#include "oa/kingdoms/sim/features/update.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/script/values.hpp"
#include "oa/sim/script_vm.hpp"
#include "oa/sim/unit_script.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <ostream>
#include <string>
#include <string_view>

namespace oa::kingdoms::app {

namespace match_calls {

audio::sound::SoundPlayback match_playback(Setup& active) {
    return {
        active.game,
        active.rules,
        active.sound_device->gate,
        active.playback,
        {active.game.view_columns, active.game.view_rows},
        active.plots,
        active.sight_words.data(),
        active.los.at(active.game.periodic_seat).data(),
        active.audio_hooks
    };
}

Setup& impact_match(void* context) {
    return match(static_cast<sim::combat::ShotEnv*>(context)->calls.context);
}

int32_t play_at(Setup& active, int32_t index, int32_t channel, const sim::map::CellPoint& pos) {
    const auto playback = match_playback(active);
    return audio::sound::audio_play_positional(
        playback.game,
        playback.settings,
        playback.gate,
        playback.state,
        {pos.x, pos.y, pos.z},
        index,
        channel,
        playback.view,
        playback.plots,
        playback.sight,
        playback.los,
        playback.hooks
    );
}

void play_transfer(void* owner, const char* name, int32_t priority, const sim::map::CellPoint& at) {
    const auto playback = match_playback(match(owner));
    (void)audio::sound::play_named_at(
        playback.game,
        playback.settings,
        playback.gate,
        playback.state,
        {at.x, at.y, at.z},
        name,
        priority,
        playback.view,
        playback.plots,
        playback.sight,
        playback.los,
        playback.hooks
    );
}

int32_t play_unit_script_sound(void* owner, uint32_t index, int32_t flags) {
    const auto& sound = *static_cast<Setup::ScriptSound*>(owner);
    auto& state = *sound.match;
    const auto* def = unit_definition(&state, *sound.unit);
    if (!def || !def->script || def->script > state.scripts.images.size())
        records::not_implemented("unit sound program");
    const auto& names = state.scripts.images[def->script - 1].strings;
    // A mod's script can name a sound past its last one.
    if (index >= names.size())
        return 0;
    return audio::sound::audio_play_positional_sound(
        match_playback(state),
        sound.unit,
        names[index].c_str(),
        static_cast<uint32_t>(flags),
        state.hot,
        state.sound_device->mixer,
        {&state, unit_in_sight}
    );
}

data::defs_sounds::MatchSounds match_sounds(Setup& active) {
    return {
        .game = active.game,
        .defer_sounds = true,
        // The slot keeps its sample for the match, even if the player raises volume later.
        .disabled = !active.sound_device->mixer.device_open,
        .context = active.sound_device,
        .load = [](void* context, const char* name) {
            return static_cast<GameSound*>(context)->load(name);
        }
    };
}

int32_t register_match_sound(void* owner, const char* file) {
    return static_cast<int32_t>(
        data::defs_sounds::register_sound_file(match_sounds(match(owner)), file)
    );
}

namespace {

/// How one class sound is chosen and where it is heard.
struct CategorySound {
    Setup& state;
    const sim::map::CellPoint* position{};
    bool silent{};
};

void choose_category(
    CategorySound request,
    int32_t category,
    const char* name,
    int32_t mode,
    int32_t volume,
    uint32_t& rolls
) {
    audio::sound::SoundHooks sound{};
    sound.context = &request;
    sound.register_file = [](void* context, const char* file) {
        return static_cast<uint32_t>(
            register_match_sound(&static_cast<CategorySound*>(context)->state, file)
        );
    };
    sound.world = [](
                      void* context, uint32_t index, int32_t priority, uint8_t repeat, int32_t level
                  ) {
        auto& current = *static_cast<CategorySound*>(context);
        if (current.silent)
            return 0;
        if (current.position)
            return play_at(current.state, static_cast<int32_t>(index), priority, *current.position);
        return audio::sound::audio_play_world_sound(
            match_playback(current.state), static_cast<int32_t>(index), priority, repeat, level
        );
    };
    auto& state = request.state;
    audio::sound::audio_play_weighted_category_sound(
        state.sounds, category, name, mode, volume, rolls, state.sound_weights, sound
    );
}

} // namespace

void play_category(
    Setup& state,
    int32_t category,
    const char* name,
    int32_t mode,
    int32_t volume,
    const sim::map::CellPoint* position
) {
    choose_category({state, position}, category, name, mode, volume, state.runtime_seed);
}

void roll_category(Setup& state, int32_t category, const char* name) {
    choose_category({state, nullptr, true}, category, name, 0, 0, state.runtime_seed);
}

void play_heard_sound(
    void* owner, int32_t category, const char* name, int32_t mode, int32_t volume
) {
    auto& state = match(owner);
    choose_category({state}, category, name, mode, volume, state.heard_seed);
}

void play_map_sound(void* owner, int32_t category, const char* name, int32_t mode, int32_t volume) {
    play_category(match(owner), category, name, mode, volume, nullptr);
}

void bind_feature_events(Setup& state) {
    auto* owner = &state;
    auto& events = state.feature_events;
    events.context = owner;
    events.session_kind = [](void* context, oa_ref32 ref) {
        return static_cast<uint32_t>(match(context).hooks.session_kind(context, ref));
    };
    events.info = [](void* context, oa_ref32 ref) -> const KingdomsPlayerInfo* {
        return player_info(context, ref);
    };
    events.player = [](void* context, oa_ref32 ref) -> const KingdomsPlayer* {
        if (!ref || ref > OA_KINGDOMS_PLAYER_RECORD_COUNT)
            return nullptr;
        return &match(context).game.players[ref - 1];
    };
    events.sequence = [](void* context, oa_ref32 ref) -> const formats::gaf::Sequence* {
        return match(context).animations.sequence(ref);
    };
    events.broadcast = [](void* context, uint32_t from, const sim::features::FeatureEvent& change) {
        records::net_send_feature_event(match(context).session, from, change);
    };
    events.directed = [](void* context,
                         uint32_t from,
                         uint32_t to,
                         const sim::features::FeatureDamageRequest& request) {
        const auto& calls = match(context).delivery.hooks;
        if (!calls.directed)
            records::not_implemented("net_send_directed");
        const auto bytes = std::bit_cast<std::array<uint8_t, sizeof request>>(request);
        calls.directed(calls.context, from, to, bytes);
    };
    auto& received = state.session.hooks;
    received.rename = [](void* context, KingdomsUnit& unit, std::string_view text, int32_t send) {
        auto& active = match(context);
        const std::string name(text);
        records::net_send_unit_name(
            active.delivery, unit, active.given_names, name.c_str(), static_cast<uint8_t>(send)
        );
        *active.report << "Unit slot " << unit.slot_index << " is named " << name << ".\n";
    };
    received.tile = [](void* context, uint16_t x, uint16_t z, int32_t reclaim) {
        sim::features::net_apply_map_tile_action(match(context).feature_events, x, z, reclaim);
    };
    received.remove_tile = [](void* context, uint16_t x, uint16_t z, int32_t remote) {
        sim::features::net_send_map_tile_action(match(context).feature_events, x, z, remote);
    };
    received.damage = [](void* context,
                         const sim::map::MapPlot* plot,
                         uint16_t x,
                         uint16_t z,
                         uint16_t amount,
                         uint8_t fire) {
        auto& changes = match(context).feature_events;
        auto& plots = changes.objects.plots;
        sim::features::net_send_tile_damage(
            changes,
            plot ? &plots[static_cast<std::size_t>(plot - plots.data())] : nullptr,
            x,
            z,
            amount,
            fire
        );
    };
    state.shot_env.feature_events = &events;
    state.shot_env.rules = &state.mod_rules;
    state.shot_env.aircraft = &state.aircraft_list;
    if (state.mod_rules.air.off_map_targets.margin_cells > 0 ||
        state.mod_rules.weapons.stacked_aircraft_damage.extra_per_cell > 0) {
        state.aircraft_room.resize(state.slots.size());
        state.met_room.resize(state.slots.size());
        state.aircraft_list = {.units = state.aircraft_room, .met = state.met_room};
    }
    state.shot_env.effects.scatter_wide = sim::features::net_send_area_tile_damage;
}

bool light_feature(Setup& state, int32_t x, int32_t z, std::ostream& out) {
    auto& events = state.feature_events;
    const auto* plot = sim::map::map_plot_cell(state.game, events.objects.plots, x, z);
    if (!plot || sim::features::burning_feature(events.objects, *plot))
        return false;
    sim::features::net_send_map_tile_action(events, x, z, 0);
    if (!sim::features::burning_feature(events.objects, *plot))
        return false;
    out << "LIGHT feature " << events.objects.definitions[plot->feature].name << " at " << x << ','
        << z << " cells\n";
    return true;
}

void tick_map_features(void* owner) {
    auto& state = match(owner);
    sim::features::FeatureUpdate update{state.feature_events, state.features.definitions};
    update.context = owner;
    update.model = [](void* context, oa_ref32 link) {
        auto& slot = match(context).models.at(link - 1).state;
        if (!slot)
            records::not_implemented("feature model");
        auto& object = slot->object;
        return sim::features::FeatureModelState{
            &object, &slot->piece(object.root_piece), slot->pieces, object.build_emitter
        };
    };
    update.advance = [](void* context, oa_ref32 emitter) {
        const auto& walk = match(context).walk;
        walk.step_emitter(walk.context, emitter);
    };
    update.create_effect = [](void* context, uint32_t capacity) -> oa_ref32 {
        auto& rings = match(context).feature_smoke;
        if (capacity != ModelSmoke::capacity)
            records::not_implemented("feature smoke capacity");
        const auto slot =
            std::find_if(rings.begin(), rings.end(), [](const auto& ring) { return !ring; });
        if (slot == rings.end())
            records::not_implemented("feature smoke storage");
        const auto link = static_cast<oa_ref32>(
            feature_smoke_base + 1 + static_cast<size_t>(slot - rings.begin())
        );
        slot->emplace(link);
        return link;
    };
    update.smoke = spawn_attached_smoke<sim::map::CellPoint, int32_t, int32_t>;
    auto& scan = update.scan;
    scan.settings = &state.rules;
    scan.sight_grid = state.sight_words;
    scan.random_state = &state.runtime_seed;
    update.hear = hear_features;
    sim::features::net_tick_map_features(update);
}

sim::script::values::ValueWorld script_values(void* owner, KingdomsUnit& unit) {
    auto& setup = match(owner);
    const auto& env = setup.env;
    sim::script::values::ValueWorld world{};
    world.grid = env.map;
    world.health_context = setup.walk.context;
    world.veteran_level = setup.walk.veteran_level;
    world.plot_count = env.plots.size();
    world.footprint = env.footprint;
    if (env.activity)
        world.orders = *env.activity;
    if (env.def_count > 0 && unit.def < static_cast<oa_ref32>(env.def_count))
        world.links.definition = env.defs + unit.def;
    if (unit.seat_byte < OA_KINGDOMS_PLAYER_RECORD_COUNT)
        world.links.seat = &setup.game.players[unit.seat_byte];
    const auto model = unit.script_machine;
    if (model && model <= setup.models.size() && setup.models[model - 1].state)
        world.table = setup.models[model - 1].table();
    if (unit.motion) {
        if (!env.motion.blocks || unit.motion > static_cast<oa_ref32>(env.motion.capacity))
            records::not_implemented("unit motion");
        world.links.motion = env.motion.blocks + unit.motion - 1;
    }
    return world;
}

void start_indexed_script(
    void* owner,
    oa_ref32 ref,
    int32_t index,
    int32_t callback,
    int32_t immediate,
    int32_t count,
    int32_t a,
    int32_t b,
    int32_t c,
    int32_t d
) {
    namespace us = oa::sim::unit_script;
    if (callback || count < 0 || count > 4)
        records::not_implemented("indexed unit script call");
    if (!ref)
        return;
    const std::array given{index, count, a, b, c, d};
    shadow_note_script(match(owner), ref, "", given);
    if (match(owner).trial_turn)
        return;
    auto script = match(owner).walk_state.unit_script(ref);
    const auto status = us::unit_script_call_index(
        script, index, {{a, b, c, d}, static_cast<uint32_t>(count)}, us::ScriptRun::deferred
    );
    if (immediate && status == us::ScriptCallStatus::started)
        match(owner).walk_state.step_script(*script.vm, 0);
}

int32_t start_unit_script(
    void* owner,
    oa_ref32 ref,
    const char* name,
    oa_ref32 callback,
    int32_t immediate,
    int32_t count,
    int32_t a,
    int32_t b,
    int32_t c,
    int32_t d
) {
    namespace vm = oa::sim::script_vm;
    namespace us = oa::sim::unit_script;
    auto& setup = match(owner);
    if (callback || count < 0 || count > 4)
        records::not_implemented("named unit script call");
    if (!ref)
        return 0;
    auto script = setup.walk_state.unit_script(ref);
    const auto names = setup.walk_state.names(setup.slots[ref - 1]);
    const std::array given{immediate, count, a, b, c, d};
    shadow_note_script(setup, ref, name, given);
    if (setup.trial_turn)
        return vm::find_script(names, name) >= 0;
    const auto status = us::unit_script_call_name(
        script,
        name,
        names,
        vm::find_script,
        {{a, b, c, d}, static_cast<uint32_t>(count)},
        us::CallForm::arguments,
        us::ScriptRun::deferred
    );
    if (immediate && status == us::ScriptCallStatus::started)
        setup.walk_state.step_script(*script.vm, 0);
    if (setup.report_combat && std::string_view(name) == "FireWeapon")
        *setup.report << "FireWeapon slot " << setup.slots[ref - 1].slot_index << " at tick "
                      << setup.game.sim_tick << '\n';
    return status == us::ScriptCallStatus::started;
}

} // namespace match_calls

} // namespace oa::kingdoms::app
