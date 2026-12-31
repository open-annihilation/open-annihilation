// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the simulation asks about a unit: its owner, definition, build menu and
// sight, and the orders each seat's squads start with.

#include "brain_library.hpp"
#include "match_setup.hpp"

#include "oa/app/brain_match/brain_notice.hpp"
#include "oa/data/mission_bind.hpp"
#include "oa/kingdoms/app/brain_publish.hpp"
#include "oa/kingdoms/audio/sound/channels.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/core/unit/motion.hpp"
#include "oa/kingdoms/data/defs_movement.hpp"
#include "oa/kingdoms/media/video/display.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/sim/ai/knowledge.hpp"
#include "oa/kingdoms/sim/ai/squads.hpp"
#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/combat/hits.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/combat/trails.hpp"
#include "oa/kingdoms/sim/core/tick.hpp"
#include "oa/kingdoms/sim/features/placement.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/movement/track.hpp"
#include "oa/kingdoms/sim/orders/build_queue.hpp"
#include "oa/kingdoms/sim/orders/build_sites.hpp"
#include "oa/kingdoms/sim/orders/builder_squads.hpp"
#include "oa/kingdoms/sim/orders/builder_tick.hpp"
#include "oa/kingdoms/sim/orders/formation_span.hpp"
#include "oa/kingdoms/sim/orders/ground_orders.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"
#include "oa/kingdoms/sim/orders/order_text.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/placement.hpp"
#include "oa/kingdoms/sim/orders/seat_orders.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/ui/unit_counters.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <span>
#include <string>

namespace oa::kingdoms::app {

namespace {

/// The helper's operation reference identifies which squad routine runs.
enum class SquadKind : oa_ref32 { builder = 1, strike, backup, vtol, helper };

/// Tests the feature under the pointer with the match's current animation records.
template <auto Check>
uint32_t command_feature(void* owner, const sim::map::MapPlot* plot) {
    auto& state = match(owner);
    return static_cast<uint32_t>(Check(
        plot, state.game, state.features.definitions.data(), state.map_features.animations.data()
    ));
}

void bind_builder_orders(Setup& setup, sim::orders::BuildSiteHooks& sites) {
    sites.phase_mark = mark_phase;
    sites.motion_probe = [](void* owner, oa_ref32 ref) -> void* {
        auto& state = match(owner);
        const auto name = state.motions.at(ref - 1).movement_class;
        auto* move = movement_class(state, name);
        if (name && !move)
            records::not_implemented("builder movement class");
        return move;
    };
    sites.probe_cell = [](void* owner,
                          void* probe,
                          int32_t origin,
                          int32_t span,
                          int32_t other,
                          int32_t rect,
                          int32_t mode,
                          int32_t limit) {
        auto& state = match(owner);
        const auto index = static_cast<size_t>(
            static_cast<data::defs_movement::MovementClass*>(probe) - state.movement.classes
        );
        sim::orders::PlacementCells cells{state.border.data(), sim::orders::k_placement_cell_limit};
        return sim::orders::sim_probe_placement(
            state.yard(state.class_paths.at(index)),
            static_cast<uint32_t>(origin),
            static_cast<uint32_t>(span),
            static_cast<uint32_t>(other),
            static_cast<uint32_t>(rect),
            static_cast<uint32_t>(mode),
            static_cast<uint32_t>(limit),
            cells
        );
    };
    sites.order_id = [](void* owner, const char* name) { return match(owner).labels.find(name); };
    setup.named_build.find_named_index = sites.order_id;
    sites.order_kind = [](void* owner, uint8_t id) { return match(owner).labels.script_at(id); };
    auto& queue = setup.order_queue.hooks;
    queue.script_at = sites.order_kind;
    queue.script_name = [](void* owner, uint8_t id) {
        return match(owner).labels.labels.at(id).name;
    };
    queue.kind_for_name = sites.order_id;
    queue.unit_definition = sites.unit_definition;
    queue.drop_marked_orders = [](void* owner, KingdomsUnit& unit, int32_t flag) {
        sim::orders::sim_drop_order_pieces(unit, static_cast<uint32_t>(flag), match(owner).pieces);
    };
    auto& pieces = setup.pieces;
    pieces.hooks.script_by_kind = sites.order_kind;
    pieces.hooks.script_id_by_name = sites.order_id;
    pieces.choice.context = &setup;
    pieces.choice.rules = setup.rules_view();
    pieces.choice.feature_can_resurrect = command_feature<sim::orders::feature_flight_mark>;
    pieces.choice.feature_can_animate = command_feature<sim::orders::feature_wide_mark>;
    pieces.choice.feature_can_reclaim = command_feature<sim::orders::feature_low_byte_mark>;
    pieces.choice.can_load =
        [](void* owner, const KingdomsUnit& actor, const KingdomsUnit& target) {
            auto& state = match(owner);
            return sim::orders::transport_can_load(
                actor,
                *unit_definition(owner, actor),
                *unit_owner(owner, actor),
                &target,
                unit_definition(owner, target),
                unit_owner(owner, target),
                state.slots,
                state.definitions,
                state.game.sea_level,
                state.game.unit_array_begin
            );
        };
    pieces.choice.local_builders = [](void* owner, int32_t mode) {
        auto& state = match(owner);
        auto tables = state.battle.tables;
        tables.seat_slots = true;
        return sim::orders::selection_is_single_transport(state.game, tables, mode);
    };
    pieces.choice.unit_at = [](void* owner, oa_ref32 ref) -> const KingdomsUnit* {
        return match(owner).pieces.hooks.unit_for_ref(owner, ref);
    };
    pieces.choice.script_index = sites.order_id;
    pieces.choice.definition_of = unit_definition;
    pieces.choice.seat_of = unit_owner;
    pieces.choice.can_help_build =
        [](void* owner, const KingdomsUnit& actor, const KingdomsUnit& target) {
            const auto& definition = *unit_definition(owner, actor);
            return sim::orders::unfinished_build_target(
                actor,
                definition,
                *unit_owner(owner, actor),
                &target,
                unit_owner(owner, target),
                build_ids(owner, definition)
            );
        };
    pieces.choice.can_repair =
        [](void* owner, const KingdomsUnit& actor, const KingdomsUnit& target) {
            return sim::orders::can_repair_target(
                actor,
                *unit_definition(owner, actor),
                *unit_owner(owner, actor),
                &target,
                unit_definition(owner, target),
                unit_owner(owner, target),
                match(owner).game.sea_level
            );
        };
    pieces.choice.weapon_of = sites.weapon_at;
    pieces.choice.selected_slot = chosen_spell;
    pieces.choice.weapon_engages = spell_damage;
    pieces.choice.excluded_types = [](void* owner, const KingdomsUnitDef& def) -> const uint32_t* {
        return match(owner).active_types.categories.masks.at(def.no_target - 1).data();
    };
    pieces.choice.behavior_hold = [](void* owner, oa_ref32 behavior) -> uint32_t {
        return match(owner).walk_state.melee_spell(behavior);
    };
    pieces.choice.behavior_stone = stone_behavior;
    pieces.choice.behavior_freeze = freeze_behavior;
    pieces.view = {setup.env.sight_words, setup.env.map.features, setup.env.plots};
    setup.order_queue.choice_hooks = &pieces.choice;
    setup.order_queue.choice_view = &pieces.view;
    setup.order_queue.assist_mode = pieces.assist_mode;
    sites.choice = &pieces.choice;
    sites.choice_view = pieces.view;
    sites.queue_script = [](void* owner,
                            uint8_t script,
                            int32_t gate,
                            KingdomsUnit* unit,
                            int32_t link,
                            const sim::map::CellPoint* point,
                            int32_t count,
                            int32_t extra,
                            int32_t mode,
                            int32_t rectangle,
                            int32_t from,
                            int32_t to) {
        auto& state = match(owner);
        if (rectangle || from || to)
            records::not_implemented("builder order rectangle");
        auto* target =
            link ? state.pieces.hooks.unit_for_ref(owner, static_cast<oa_ref32>(link)) : nullptr;
        issue_match_order(
            owner,
            script,
            gate,
            *unit,
            target,
            point,
            count,
            extra,
            mode,
            rectangle,
            nullptr,
            nullptr
        );
    };
}

} // namespace

namespace match_calls {

uint32_t display_clock(Setup& setup) {
    // A fixed replay advances the display by the same 30 Hz steps as the
    // simulation. Time spent loading assets is outside the replay timeline.
    if (setup.clock.lock_step && setup.clock.lock_ratio) {
        // The clock moves once a picture, and both ticks of a picture read the
        // same value. The first picture already reads one picture's steps.
        constexpr uint32_t picture = 2;
        const uint32_t tick = std::max(setup.game.sim_tick, 1u);
        return (tick + picture - 1) / picture * picture;
    }
    return video::video_scale_display_clock(setup.display, {.seconds = elapsed});
}

KingdomsPlayer* unit_owner(void* context, const KingdomsUnit& unit) {
    auto& queue = match(context).order_queue;
    return queue.hooks.player_from_ref(queue.hooks.context, unit.seat);
}

const KingdomsUnitDef* unit_definition(void* context, const KingdomsUnit& unit) {
    const auto& sight = match(context).sight;
    return sight.definition(sight.context, unit.def);
}

uint32_t chosen_spell(void* owner, const KingdomsUnit& unit) {
    return sim::combat::sim_selected_spell(unit, *unit_definition(owner, unit));
}

data::defs_movement::MovementClass* movement_class(Setup& state, oa_ref32 name) {
    if (!name)
        return nullptr;
    auto* end = std::end(state.movement.classes);
    auto* move = std::find_if(std::begin(state.movement.classes), end, [name](const auto& value) {
        return value.name == name;
    });
    return move == end ? nullptr : move;
}

std::span<const uint16_t> build_menu(void* owner, const KingdomsUnitDef& def) {
    const std::span<const uint16_t> entries = match(owner).active_types.products;
    const size_t first = def.build_list_b - 1u;
    if (first >= entries.size() || def.build_list_a > entries.size() - first)
        return {};
    return entries.subspan(first, def.build_list_a);
}

std::span<const int16_t> build_ids(void* owner, const KingdomsUnitDef& type) {
    const auto ids = build_menu(owner, type);
    // The order lookup reads the same 16-bit words as signed ids.
    return {reinterpret_cast<const int16_t*>(ids.data()), ids.size()};
}

sim::orders::CategoryTable category_table(void* owner, oa_ref32 link) {
    const auto& words = match(owner).active_types.categories.masks.at(link - 1);
    return sim::orders::CategoryTable{words.data(), static_cast<uint32_t>(words.size())};
}

sim::map::UnitWindow seat_units(void* owner, const KingdomsPlayer& player) {
    auto& slots = match(owner).slots;
    if (player.units_begin > player.units_end || player.units_end >= slots.size())
        records::not_implemented("seat unit window");
    return {slots.data() + player.units_begin, slots.data() + player.units_end};
}

int32_t unit_in_sight(void* context, const KingdomsPlayer& viewer, const KingdomsUnit& unit) {
    auto& state = match(context);
    const auto* def = unit_definition(context, unit);
    if (!def)
        records::not_implemented("sight definition");
    return sim::visibility::ui_hud_format_unit_number(
        state.game,
        viewer.index,
        unit,
        *def,
        state.rules,
        state.sight.buffers,
        state.mod_rules.air.off_map_targets.margin_cells
    );
}

bool brain_sees_unit(void* context, uint8_t viewer, uint16_t slot) {
    auto& state = match(context);
    if (state.env.units == nullptr || viewer >= OA_KINGDOMS_PLAYER_COUNT)
        return false;
    if (slot >= static_cast<uint32_t>(state.env.unit_count))
        return false;
    return unit_in_sight(context, state.game.players[viewer], state.env.units[slot]) != 0;
}

BrainMatchSources brain_sources(Setup& setup) {
    BrainMatchSources brains;
    brains.game = &setup.game;
    brains.units = setup.env.units;
    brains.unit_count = setup.env.unit_count;
    brains.defs = setup.env.defs;
    brains.def_count = setup.env.def_count;
    brains.pools = setup.pools.data();
    brains.pool_count = static_cast<int>(setup.pools.size());
    brains.queue = &setup.order_queue;
    brains.pieces = &setup.pieces;
    brains.products = setup.active_types.products;
    brains.info = setup.info;
    brains.info_count = OA_KINGDOMS_PLAYER_RECORD_COUNT;
    brains.bind_extras = bind_brain_extras;
    brains.extras_context = &setup;
    bind_brain_sight(
        brains,
        brain_sees_unit,
        &setup,
        setup.weapons.data(),
        static_cast<int>(setup.weapons.size())
    );
    return brains;
}

void set_squad_formation(void* owner, KingdomsPlayer* player, int32_t number, int32_t value) {
    if (!player || !player->squads)
        return;
    auto& rows = match(owner).squads.at(player->index);
    auto copy = std::bit_cast<sim::orders::FormationSlots>(rows);
    sim::orders::sim_set_slot_watched(player, number, value, copy.data());
    rows = std::bit_cast<squads::SquadTable>(copy);
}

oa_ref32 start_orders(void* context, KingdomsPlayer& player) {
    auto& setup = match(context);
    const auto seat = player.index;
    if (seat >= OA_KINGDOMS_PLAYER_COUNT || &setup.game.players[seat] != &player)
        records::not_implemented("order seat");
    note_brain_opening(setup, seat);
    auto& store = setup.order_stores[seat];
    store.count = 0;
    store.first = 1u + static_cast<oa_ref32>(seat * store.helpers.size());
    sim::orders::SeatSquadBindings bindings{};
    bindings.table = seat + 1u;
    bindings.builder = static_cast<oa_ref32>(SquadKind::builder);
    bindings.strike = static_cast<oa_ref32>(SquadKind::strike);
    bindings.backup = static_cast<oa_ref32>(SquadKind::backup);
    bindings.vtol = static_cast<oa_ref32>(SquadKind::vtol);
    bindings.helper = static_cast<oa_ref32>(SquadKind::helper);
    auto& links = bindings.links;
    links.list_entry = [](void* owner, oa_ref32 position) -> oa_ref32 {
        const auto offset = position - 1;
        if (!position || offset % sizeof(oa_ref32))
            records::not_implemented("squad member position");
        return match(owner).member_slots.at(offset / sizeof(oa_ref32));
    };
    links.context = context;
    links.seat_at = [](void* owner, oa_ref32 ref) -> KingdomsPlayer* {
        return ref && ref <= OA_KINGDOMS_PLAYER_COUNT ? &match(owner).game.players[ref - 1]
                                                      : nullptr;
    };
    links.table_at = [](void* owner, oa_ref32 ref) -> sim::orders::BuildSquadTable* {
        return ref && ref <= OA_KINGDOMS_PLAYER_COUNT ? &match(owner).order_tables[ref - 1]
                                                      : nullptr;
    };
    links.state_at = [](void* owner, oa_ref32 ref) -> sim::orders::SquadState* {
        const auto offset = ref - 1u;
        if (!ref || offset % sizeof(sim::orders::SquadState) != 0)
            return nullptr;
        const auto index = offset / sizeof(squads::SquadTable);
        const auto slot = offset % sizeof(squads::SquadTable) / sizeof(sim::orders::SquadState);
        return index < OA_KINGDOMS_PLAYER_COUNT ? &match(owner).squads[index][slot] : nullptr;
    };
    links.unit_at = [](void* owner, oa_ref32 ref) -> KingdomsUnit* {
        auto& active = match(owner);
        const auto offset = ref - active.game.unit_array_begin;
        if (offset % sizeof(KingdomsUnit) != 0 || ref > active.game.unit_array_end)
            return nullptr;
        return &active.slots[offset / sizeof(KingdomsUnit)];
    };
    links.squad_at = [](void* owner, oa_ref32 ref) -> sim::orders::BuildSquad* {
        for (auto& storage : match(owner).order_stores) {
            const auto index = ref - storage.first;
            if (index < storage.count)
                return &storage.helpers[index];
        }
        return nullptr;
    };
    auto& ai = setup.ai_hooks[seat];
    ai.context = context;
    // The pointers stay set when no brain is seated. A null match keeps the
    // original computer player. The match is seated after these hooks.
    ai.brain_seated = [](void* owner, uint8_t playing) {
        return brain_match_playing(match(owner).brain_match.get(), playing);
    };
    ai.play_brain = [](void* owner, uint8_t playing) {
        auto& state = match(owner);
        auto* brains = state.brain_match.get();
        if (!brain_match_playing(brains, playing))
            return;
        brain_match_play(brains, playing);
        if (brain_match_playing(brains, playing))
            return;

        // A script can also take the local seat. Give it the same controller
        // as a built-in opponent, starting with the next turn.
        state.game.players[playing].status = tick::seat_mode_remote;
        state.ai_hooks[playing].enabled = true;
        const auto stop = brain_match_stopped(brains, playing);
        const std::string line =
            oa::app::brain_notice(oa::app::brain_stopped_words, stop.name, stop.reason);
        announce_battle_line(owner, line.c_str());
    };
    ai.brain_retargets = [](void* owner, uint8_t playing) {
        return (brain_duties(match(owner), playing) & static_cast<uint8_t>(BrainDuty::retarget)) !=
               0;
    };
    ai.note_retarget = [](void* owner, uint8_t) { shadow_section(match(owner), "retarget"); };
    ai.clock = profile_clock(setup);
    ai.enabled = player.status == tick::seat_mode_remote;
    ai.units_per_player = setup.rules.unit_modulus;
    ai.mission_kind = mission::campaign_kind(&setup.selected.header);
    ai.formation_ready_tick = setup.selected.seats[seat].mass_attack_tick;
    ai.orders.context = context;
    ai.orders.sites.context = context;
    ai.orders.sites.links = links;
    ai.orders.sites.seat_pictures = setup.status.pictures;
    auto& builders = setup.builders[seat];
    ai.orders.primary = setup.builder_sites().primary;
    builders.gather = &setup.builder_nearby;
    builders.gather->accepted = {setup.builder_units.data(), 0, sim::orders::k_nearby_unit_limit};
    builders.motion_site_lists =
        [](void* owner, const KingdomsUnit& unit) -> const sim::orders::MotionSiteLists* {
        auto& state = match(owner);
        const auto name = state.motions.at(unit.motion - 1).movement_class;
        if (!name)
            return nullptr;
        const auto* move = movement_class(state, name);
        if (!move)
            records::not_implemented("builder movement class");
        return &state.class_paths.at(static_cast<size_t>(move - state.movement.classes)).lists;
    };
    builders.squad.seat_units = seat_units;
    builders.squad.hud_interest =
        [](void* owner, const KingdomsPlayer* viewer, const KingdomsUnit& candidate) {
            return unit_in_sight(owner, *viewer, candidate);
        };
    ai.orders.issue_matching = [](void* owner,
                                  KingdomsPlayer* issuer,
                                  int32_t number,
                                  int32_t command,
                                  int32_t gate,
                                  int32_t link,
                                  const int32_t point[3],
                                  int32_t count,
                                  int32_t extra) {
        if (!issuer)
            records::not_implemented("squad issuer");
        auto& active = match(owner);
        auto* target =
            link ? active.pieces.hooks.unit_for_ref(owner, static_cast<oa_ref32>(link)) : nullptr;
        const sim::orders::OrderPoint destination{point[0], point[1], point[2]};
        sim::orders::issue_squad_order(
            seat_units(owner, *issuer),
            static_cast<uint32_t>(number),
            {static_cast<uint32_t>(command), gate, target, &destination, count, extra},
            active.order_queue
        );
    };
    ai.orders.motion_gate = [](void* owner, const KingdomsUnit& actor) {
        return static_cast<int32_t>(match(owner).motions.at(actor.motion - 1).movement_class);
    };
    ai.orders.probe_placement = builders.squad.probe_placement = [](void* owner,
                                                                    const KingdomsUnit& actor,
                                                                    int32_t origin,
                                                                    int32_t span,
                                                                    int32_t other,
                                                                    int32_t rect,
                                                                    int32_t mode,
                                                                    int32_t water) {
        const auto& site = match(owner).ai_hooks.at(actor.seat_byte).orders.sites;
        auto* probe = site.motion_probe(owner, actor.motion);
        return site.probe_cell(owner, probe, origin, span, other, rect, mode, water);
    };
    builders.squad.links = links;
    builders.squad.sea_level = setup.game.sea_level;
    builders.squad.commander_keeps_orders =
        setup.mod_rules.ai.commander_keeps_orders_when_damaged.enabled;
    ai.orders.retarget_out_of_range = setup.mod_rules.weapons.retarget_out_of_range.enabled;
    if (const auto& wing = setup.mod_rules.ai.patrol_group_size; wing.enabled)
        ai.orders.patrol_size = wing.units;
    if (const auto& wave = setup.mod_rules.ai.attack_wave_size; wave.enabled)
        builders.wave_size = wave.units;
    if (setup.mod_rules.ai.builder_withhold_threshold.enabled)
        builders.monarch_rests = [](void* owner, uint8_t seat) {
            auto& active = match(owner);
            const auto units = seat_units(owner, active.game.players[seat]);
            const auto builds = [&](const KingdomsUnit& unit) {
                const auto* def = active.builders.at(seat).squad.unit_definition(owner, unit);
                return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && unit.build_remaining == 0.0F &&
                       def != nullptr && def->build_list_a != 0;
            };
            int32_t count = 0;
            for (const auto* unit = units.begin; unit != nullptr && unit <= units.end; ++unit)
                count += builds(*unit) ? 1 : 0;
            return count >= active.mod_rules.ai.builder_withhold_threshold.builders;
        };
    builders.squad.build_ids = build_ids;
    builders.squad.repair_list = [](void* owner, oa_ref32 ref) {
        return ref == 1 ? &match(owner).repairs : nullptr;
    };
    builders.squad.repair_storage = [](void* owner, oa_ref32 ref) -> std::span<oa_ref32> {
        if (ref != 1)
            records::not_implemented("repair list storage");
        return match(owner).repair_units;
    };
    builders.squad.plots = setup.env.plots;
    builders.squad.unit_array = [](void* owner, const KingdomsGame&) {
        auto& env = match(owner).env;
        return sim::map::UnitWindow{env.units, env.map.units_end};
    };
    builders.squad.unit_motion = [](void* owner,
                                    const KingdomsUnit& unit) -> const sim::movement::Motion* {
        return &match(owner).motions.at(unit.motion - 1);
    };
    ai.orders.assign_squad = builders.squad.assign_squad = setup.env.calls.assign_squad;
    ai.orders.squads = &builders.squad;
    ai.orders.unit_carrier =
        builders.squad.unit_carrier = [](void* owner, const KingdomsUnit& unit) {
            return match(owner).pieces.hooks.unit_for_ref(owner, unit.carrier);
        };
    ai.orders.unit_definition = builders.squad.unit_definition;
    auto& search = ai.orders.nearby;
    search.context = context;
    search.unit_definition = ai.orders.unit_definition;
    ai.orders.queue = builders.squad.queue = &setup.order_queue;
    ai.orders.pool = {setup.env.units, setup.env.map.units_end};
    search.unit_owner = ai.orders.unit_owner = builders.squad.unit_owner;
    search.slot_weapon = ai.orders.slot_weapon =
        builders.squad.slot_weapon = [](void* owner, const KingdomsUnit& unit, int32_t slot) {
            const auto index = static_cast<uint8_t>(slot);
            if (index >= std::size(unit.weapons))
                records::not_implemented("unit spell slot");
            return sim::combat::weapon_from(
                match(owner).shot_env.weapons, unit.weapons[index].weapon
            );
        };
    search.defined_weapon =
        builders.squad.defined_weapon = [](void* owner, const KingdomsUnitDef& def, int32_t slot) {
            return sim::combat::weapon_from(
                match(owner).shot_env.weapons,
                sim::combat::slot_reference(def, static_cast<uint8_t>(slot))
            );
        };
    search.motion_marks = [](void* owner, const KingdomsUnit& actor) -> uint16_t {
        return match(owner).motions.at(actor.motion - 1).flags;
    };
    search.heading_between =
        [](void*, const sim::map::CellPoint& from, const sim::map::CellPoint& to) {
            return static_cast<int16_t>(sim::movement::sim_heading_between_points(from, to));
        };
    search.category_words =
        [](void* owner, const KingdomsUnitDef& def, int32_t which) -> const uint32_t* {
        const auto link = which == 3
                              ? def.no_target
                              : sim::orders::bad_target_table(def, static_cast<uint32_t>(which));
        return match(owner).active_types.categories.masks.at(link - 1).data();
    };
    ai.orders.bad_target =
        [](void* owner, const KingdomsUnitDef& def, int32_t slot, uint16_t type) {
            const auto link = sim::orders::bad_target_table(def, static_cast<uint32_t>(slot));
            const auto& words = match(owner).active_types.categories.masks.at(link - 1);
            return sim::orders::category_contains(
                {words.data(), static_cast<uint32_t>(words.size())}, type
            );
        };
    search.weapon_damage = [](void* owner,
                              const KingdomsUnit& actor,
                              const KingdomsUnit& target,
                              uint32_t slot) {
        return sim::combat::sim_slot_target_range(match(owner).announcements, actor, target, slot);
    };
    search.weapon_min_range = [](void* owner,
                                 const KingdomsUnit& actor,
                                 const KingdomsUnit& target,
                                 uint32_t slot) -> int32_t {
        return sim::combat::sim_slot_inside_minimum_range(
            match(owner).shot_env.weapons, actor, target, slot
        );
    };
    search.damage_divisor = builders.squad.weapon_damage = spell_damage;
    search.behavior_extra = melee_query;
    search.behavior_stone = stone_query;
    search.behavior_freeze = freeze_query;
    search.behavior_hold = mind_query;
    ai.orders.behavior_byte = spell_behavior;
    search.weapon_range = [](void* owner, const KingdomsUnit& unit, uint32_t slot) {
        return sim::combat::sim_spell_range(match(owner).shot_env.weapons, unit, slot);
    };
    ai.orders.current_target = [](void* owner, KingdomsUnit& unit, int32_t slot) {
        return sim::combat::sim_weapon_target(
            match(owner).shot_env, unit, static_cast<uint8_t>(slot)
        );
    };
    ai.orders.store_target =
        [](void* owner, KingdomsUnit& unit, KingdomsUnit& target, int32_t slot) {
            sim::combat::sim_set_weapon_target(
                match(owner).shot_env, unit, target, static_cast<uint32_t>(slot)
            );
        };
    auto& reactions = builders.squad;
    reactions.play_alarm = [](void* owner, KingdomsUnit&) {
        auto& state = match(owner);
        audio::sound::audio_alarm_monitor(elapsed(owner), state.alarm_deadline, state.alerts);
    };
    reactions.on_screen = [](void* owner, KingdomsUnit& unit) -> int32_t {
        auto& state = match(owner);
        return ui::hud::unit_listed({state.game, state.slots, state.hot}, unit);
    };
    reactions.play_unit_sound = [](void* owner, KingdomsUnit& unit) {
        auto& state = match(owner);
        audio::sound::audio_play_unit_sound(
            unit, elapsed(owner), state.attack_deadline, state.alerts
        );
    };
    reactions.weapon_query = ai.orders.behavior_byte;
    reactions.weapon_damage = spell_damage;
    reactions.activity_byte = [](void* owner, const KingdomsUnit& unit) {
        auto& state = match(owner);
        const auto* order = state.formations.order(unit.node_list);
        const auto* script = order ? state.labels.script_at(order->kind) : nullptr;
        if (!script)
            records::not_implemented("reaction order");
        return script->code;
    };
    reactions.in_range = search.weapon_damage;
    reactions.bad_target = search.weapon_min_range;
    reactions.selected_weapon = [](void* owner, const KingdomsUnit& unit) {
        return static_cast<uint8_t>(chosen_spell(owner, unit));
    };
    reactions.owner_table = [](void* owner, KingdomsPlayer& player) {
        return &match(owner).order_tables.at(player.index);
    };
    reactions.category_table = category_table;
    reactions.order_at = [](void* owner, oa_ref32 link) -> const sim::orders::KingdomsOrder* {
        return match(owner).formations.order(link);
    };
    reactions.current_target = [](void* owner, const KingdomsUnit& unit, uint32_t slot) {
        auto& state = match(owner);
        return sim::combat::sim_weapon_target(
            state.shot_env, state.slots.at(unit.slot_index), slot
        );
    };
    reactions.set_target =
        [](void* owner, KingdomsUnit& unit, KingdomsUnit& target, uint32_t slot) {
            sim::combat::sim_set_weapon_target(match(owner).shot_env, unit, target, slot);
        };
    ai.orders.clear_target = [](void* owner, KingdomsUnit& unit, int32_t slot) {
        sim::combat::sim_clear_weapon_target(
            match(owner).shot_env, unit, static_cast<uint8_t>(slot)
        );
    };
    ai.orders.switch_weapon = [](void* owner, KingdomsUnit& unit, int32_t slot) {
        sim::combat::sim_switch_weapon(unit, static_cast<uint8_t>(slot), match(owner).shot_env);
    };
    ai.orders.mana_cost = [](void* owner, const KingdomsWeapon& weapon, const KingdomsUnit& unit) {
        return static_cast<float>(sim::combat::mana_per_shot(weapon, &unit, match(owner).walk));
    };
    ai.orders.sites.squad_position = [](void* owner,
                                        const sim::orders::BuildSquad& squad,
                                        sim::map::CellPoint& point) -> uint8_t {
        auto& active = match(owner);
        const auto& current = active.builders.at(squad.table - 1);
        // A builder with a live site stands on that cell. Everyone else uses the average.
        int32_t out[3]{point.x, point.y, point.z};
        if (squad.operations == static_cast<oa_ref32>(SquadKind::builder)) {
            if (!sim::orders::sim_squad_anchor_position(
                    squad, out, active.builder_sites(), current
                ))
                return 0;
        } else if (!sim::orders::sim_average_squad_position(squad, out, 0, current.squad)) {
            return 0;
        }
        point = {out[0], out[1], out[2]};
        return 1;
    };
    auto& sites = ai.orders.sites;
    sites.site_measure = [](void* owner, const sim::orders::BuildSquad& squad, int32_t category) {
        return sim::orders::sim_sum_squad_footprint_span(
            squad, category, match(owner).builders.at(squad.table - 1).squad
        );
    };
    sites.order_count = [](void* owner, const sim::orders::BuildSquad& squad, int32_t category) {
        return sim::orders::sim_sum_squad_weapon_field(
            squad, category, match(owner).builders.at(squad.table - 1).squad
        );
    };
    sites.build_progress = [](void* owner, const sim::orders::BuildSquad& squad, int32_t category) {
        return sim::orders::sim_count_squad_class(
            squad, category, match(owner).builders.at(squad.table - 1).squad
        );
    };
    sites.definition_array = [](void* owner, oa_ref32 ref) -> const KingdomsUnitDef* {
        auto& state = match(owner);
        return ref && ref == state.game.unit_defs ? state.env.defs : nullptr;
    };
    search.type_limit = [](void* owner, int32_t seat, uint32_t type, int32_t count) {
        const auto& state = match(owner);
        return state.env.calls.seat_type_limit(owner, static_cast<uint32_t>(seat), type, count);
    };
    search.build_entries = [](void* owner, const KingdomsUnitDef& def) -> const uint16_t* {
        return build_menu(owner, def).data();
    };
    search.side_text = [](void* owner, const KingdomsUnitDef& def) {
        return match(owner).types.units.at(def.id).assets.side.c_str();
    };
    search.yard_mark = [](void* owner, const KingdomsUnitDef& def) -> const uint8_t* {
        const auto& yard = match(owner).types.units.at(def.id).assets.yard;
        return yard.empty() ? nullptr : yard.data();
    };
    search.yard_cell = [](void* owner,
                          sim::orders::SeatPicture& picture,
                          const KingdomsUnitDef& def,
                          const sim::map::CellPoint& point,
                          uint32_t& cell) -> uint8_t {
        auto& state = match(owner);
        for (const auto* data : state.seat_data) {
            if (data && data->picture == &picture) {
                const auto& yard = state.types.units.at(def.id).assets.yard;
                const auto* weapon = sim::combat::weapon_from(state.shot_env.weapons, def.weapon_1);
                return sim::map::map_find_build_cell(
                    data->seat,
                    def,
                    yard.empty() ? nullptr : yard.data(),
                    weapon,
                    point,
                    static_cast<int32_t>(cell),
                    &cell,
                    state.env.map,
                    state.env.footprint
                );
            }
        }
        records::not_implemented("builder seat");
    };
    search.feature_cell = [](void* owner,
                             sim::orders::SeatPicture&,
                             const KingdomsUnitDef& def,
                             const sim::map::CellPoint& point,
                             uint32_t& cell) {
        auto& state = match(owner);
        const auto& yard = state.types.units.at(def.id).assets.yard;
        const auto samples = state.sites.storage.first(static_cast<size_t>(state.sites.count));
        return sim::features::sim_nearest_open_feature(
            def,
            yard.data(),
            point,
            static_cast<int32_t>(cell),
            cell,
            samples,
            state.env.map,
            state.env.footprint
        );
    };
    sites.place_footprint = [](void* owner,
                               uint32_t index,
                               const sim::map::CellPoint& point,
                               int32_t radius,
                               const KingdomsUnitDef& def,
                               sim::map::CellPoint& placed) {
        const auto& orders = match(owner).ai_hooks.at(index).orders;
        return sim::orders::snap_build_cell(
            static_cast<int32_t>(index),
            point,
            static_cast<uint32_t>(radius),
            def,
            placed,
            orders.sites.seat_pictures,
            orders.nearby
        );
    };
    sites.piece_index = [](void* owner, uint32_t index, const KingdomsUnit& factory, int32_t flag) {
        auto& state = match(owner);
        auto& orders = state.ai_hooks.at(index).orders;
        return static_cast<uint32_t>(sim::orders::draw_build_entry(
            static_cast<int32_t>(index),
            factory,
            flag,
            state.env.defs,
            orders.sites.seat_pictures,
            state.clock.generator,
            orders.nearby
        ));
    };
    sites.piece_class = [](void* owner, uint32_t index, uint32_t piece) {
        auto& state = match(owner);
        return sim::ai::knowledge::sim_live_type_count(
            state.game, state.knowledge.at(index).value(), piece
        );
    };
    sites.unit_definition = setup.sight.definition;
    sites.weapon_at = [](void* owner, oa_ref32 ref) {
        return sim::combat::weapon_from(match(owner).shot_env.weapons, ref);
    };
    sites.pool_at = [](void* owner, oa_ref32 ref) -> const KingdomsPlayerPool* {
        return ref ? &match(owner).pools.at(ref - 1) : nullptr;
    };
    sites.shot_cost = ai.orders.mana_cost;
    sites.weapon_behavior = melee_query;
    sites.weapon_reach = spell_damage;
    sites.build_by_name = &setup.named_build;
    sites.pieces = &setup.pieces;
    sites.map_world = &setup.env.map;
    sites.footprint = &setup.env.footprint;
    sites.order_at = [](void* owner, oa_ref32 ref) -> sim::orders::KingdomsOrder* {
        return match(owner).formations.order(ref);
    };
    ai.orders.set_slot_changed = set_squad_formation;
    ai.orders.phase_sample = [](void* owner, KingdomsGame& game, int32_t mark) {
        mark_phase(owner, game.phase_timer, mark);
    };
    sites.note_empty_slot = [](void* owner, oa_ref32 ref, int32_t number, int32_t value) {
        auto& orders = match(owner).ai_hooks.at(ref - 1).orders;
        const auto& lookup = orders.sites.links;
        orders.set_slot_changed(owner, lookup.seat_at(lookup.context, ref), number, value);
    };
    bind_builder_orders(setup, sites);
    builders.build = sites;
    ai.run_squad = [](void* owner, sim::orders::BuildSquad& squad) {
        auto& active = match(owner);
        const auto index = squad.table - 1;
        auto& orders = active.ai_hooks.at(index).orders;
        auto& random = active.clock.generator;
        switch (static_cast<SquadKind>(squad.operations)) {
        case SquadKind::builder:
            shadow_section(active, "builder");
            sim::orders::sim_tick_builder(
                squad, active.game, random, active.builder_sites(), active.builders.at(index)
            );
            break;
        case SquadKind::strike:
            shadow_section(active, "strike");
            sim::orders::sim_tick_build_queue(squad, active.game, random, orders);
            break;
        case SquadKind::backup:
            shadow_section(active, "rally");
            sim::orders::sim_tick_backup_squad(squad, active.game, orders);
            break;
        case SquadKind::vtol:
            shadow_section(active, "air-patrol");
            sim::orders::sim_tick_vtol_squad(squad, active.game, random, orders);
            break;
        case SquadKind::helper:
            shadow_section(active, "rest");
            sim::orders::sim_tick_squad_helper(squad, active.game);
            break;
        default:
            records::not_implemented("squad operation");
        }
    };
    sim::orders::sim_init_seat_orders(
        setup.order_tables[seat],
        seat + 1u,
        player,
        store,
        setup.game,
        setup.clock.generator,
        bindings
    );
    // Seat ranges store slot numbers. The retarget walk advances by record bytes.
    setup.order_tables[seat].cursor =
        setup.game.unit_array_begin +
        static_cast<oa_ref32>(player.units_end * sizeof(KingdomsUnit));
    return bindings.table;
}

void clear_target(void* owner, KingdomsUnit& unit, uint32_t slot) {
    sim::combat::sim_clear_weapon_target(match(owner).shot_env, unit, slot);
}

std::string unit_counter_line(Setup& setup, const KingdomsUnit& unit) {
    const auto* definition = unit_definition(&setup, unit);
    if (definition == nullptr ||
        (definition->capability_flags & OA_KINGDOMS_CAP_CAN_TRANSPORT) == 0)
        return {};
    oa::ui::unit_counters::UnitFigures figures;
    figures.capacity = definition->transport_capacity;
    figures.flies = (definition->trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
    figures.carried = static_cast<uint32_t>(
        sim::orders::util_count_children(unit, setup.slots, setup.game.unit_array_begin)
    );
    const auto& rule = setup.view_hacks.unit_counters;
    return oa::ui::unit_counters::unit_counter_lines(figures, {false, rule.transport}).transport;
}

} // namespace match_calls

} // namespace oa::kingdoms::app
