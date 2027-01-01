// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/core/game_state.h"
#include "oa/sim/ai.hpp"
#include "oa/sim/unit_events/carry.hpp"
#include "oa/sim/scenario/commander_rules.hpp"
#include "tick_internal.hpp"
#include "enhanced_state.hpp"
#include "oa/data/enhanced_mode.hpp"
#include "route_prefix.hpp"
#include "preferred_search_candidate.hpp"
#include "oa/sim/ground_orders/shared_routes.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>

namespace oa::sim::match_runtime {
using data::enhanced_mode::Feature;

namespace {
// Ticks between a player slot's deadlines: the local slot's outcome checks,
// the slot's economy settlement and the viewpoint's contact scan.
constexpr uint32_t player_update_period = 30;
constexpr uint32_t distributed_seed_step_limit = 256;
} // namespace

void Match::tick() {
    // The load's pass comes first, if the tick's driver has not run it.
    run_load_pass();
    // A running game has no commander to place.
    commander_placement_ = CommanderPlacement::none;
    if (trace_)
        trace_->sample(*this);
    TickHost host(*this);
    tick(host);
    // A match's start draws the build grids before its first unit. A match
    // nothing started that way draws them here; a later tick finds them drawn.
    sim::ai::prepare_match_computer_players(*this);
    // From the first tick on, a hook installed on a seat is not handed the
    // start's draws: that seat came to its player after the start.
    setup_held_.fill(false);
    update_player_slots();
    mark_profile(OA_PROFILE_LOGIC);
    // The features step after the players' tick; the reproduction pass
    // reads the ground occupant of the plot it visits.
    project_plot_occupants();
    sim::feature_runtime::tick_features(state(), feature_host());
    // The wind is rescheduled after the players' tick, so the economy and
    // the computer players read the wind of the tick before; the effect
    // lists flush last.
    refresh_wind();
    if (strategic_environment_) {
        strategic_environment_->maximum_wind = environment_wind_.maximum_strength;
        strategic_environment_->normalized_wind = environment_wind_.normalized_strength;
        strategic_environment_->tidal_strength = input_.tidal_strength;
    }
    // The meteor storm steps after the wind.
    if (meteor.step != nullptr)
        meteor.step(meteor.context);
    mark_profile(OA_PROFILE_MISC);
    sim::effect_particles::tick_particles(*effects_, state().game, effect_host());
    finish_group_searches();
    mark_profile(OA_PROFILE_SFX);
    // The game lets the viewer's remembered sight lapse after its batch of
    // ticks, compacting the memory every time; the match steps one tick.
    auto context = sight_context();
    sim::visibility_state::expire_remembered_sight(
        remembered_sight_, simulation_.tick, true, context
    );
    mark_profile(OA_PROFILE_MISC);
    // Last, each held debris piece starts its puff or spark, once a tick
    // whether the tick is drawn or not, from the debris table the tick leaves.
    sim::effect_particles::start_debris_particles(*effects_, state().game, effect_host());
    mark_profile(OA_PROFILE_SFX);
    // Share-panel structure gifts that waited out their time go across after
    // the tick (sharing.structure-gift-rate-limit).
    give_due_structure_gifts();
    follow_share_threshold_percents();
}

void Match::finish_load() {
    if (load_finished_)
        return;
    load_finished_ = true;
    load_pass_waiting_ = true;
    load_tick_ = simulation_.tick;
    // Commander placement draws the build grids before this pass. The pass
    // keeps those draws. A restored opening keyframe does not store this bit,
    // so a pass that has not drawn yet still draws.
    const auto* computers =
        static_cast<const sim::ai::ComputerPlayers*>(computer_player_state_.get());
    grids_drawn_before_load_pass_ = computers != nullptr && computers->initialized != 0;
}

void Match::run_load_pass() {
    if (!load_pass_waiting_)
        return;
    load_pass_waiting_ = false;
    // The pass belongs to the load's tick, whatever tick the clock reached.
    const uint32_t clock_tick = simulation_.tick;
    simulation_.tick = load_tick_;
    auto& game = state().game;
    std::array<std::array<float, 2>, OA_PLAYER_COUNT> stores{};
    for (std::size_t player = 0; player < stores.size(); ++player)
        stores[player] = {game.players[player].energy, game.players[player].metal};
    // The opening pass is stored in a keyframe and the setup flag is not. A
    // restored opening keyframe keeps the pass, so draws that placement did
    // not take have to be allowed again. Grids the commanders already drew
    // stay. A later pass keeps the records already prepared.
    if (load_tick_ == 0 && !grids_drawn_before_load_pass_)
        sim::ai::computer_players_reopen_setup(sim::ai::match_computer_players(*this));
    sim::ai::prepare_match_computer_players(*this);
    advance_path_search();
    finish_group_searches();
    update_player_slots();
    if (!input_.resuming_saved_game) {
        for (std::size_t player = 0; player < stores.size(); ++player) {
            game.players[player].energy = stores[player][0];
            game.players[player].metal = stores[player][1];
        }
        // The stores the pass settled are put back, so the next settlement
        // does not measure from what the pass left.
        for (auto& spending : settled_spending_)
            spending.stores_left_known = false;
    }
    simulation_.tick = clock_tick;
}

void Match::update_player_slots() {
    for (std::size_t player = 0; player < world_.players.size(); ++player) {
        auto& record = match_player(*this, player);
        const auto index = static_cast<uint8_t>(player);
        if (!sim::simulation_state::player_slot_active(index, record))
            continue;
        // The player's controller (Player.controller) runs when it has
        // one, and its watch when it has none, then its knowledge refresh
        // and its units' sight stamps; the
        // economy settles and, in the viewpoint slot (Game.viewpoint_player),
        // contacts are scanned only when the slot's deadline
        // (Player.next_economy_tick) comes due; the deadline advances by the
        // period, not from the current tick.
        if (sim::ai::player_has_controller(record))
            run_player_controller(index);
        else
            run_player_watch(index);
        refresh_player_knowledge(index);
        update_player_sight(record);
        if (record.next_economy_tick > simulation_.tick)
            continue;
        record.next_economy_tick += player_update_period;
        if (player == state().game.local_player_index)
            advance_local_outcome();
        // Only a local or computer player still in the game settles its
        // economy, and none does once the outcome countdown runs or the game
        // is decided.
        if (sim::simulation_state::player_participating(record) &&
            (record.status == OA_PLAYER_STATUS_LOCAL ||
             record.status == OA_PLAYER_STATUS_COMPUTER) &&
            (outcome_state_.flags & sim::scenario::outcome_flag::finished) == 0 &&
            outcome_state_.countdown < 0)
            update_player_economy(player);
        // Allied vision rebuilds the sight stamps here once an alliance or
        // the viewpoint changed.
        follow_alliances_in_sight();
        if (player == state().game.viewpoint_player)
            scan_contacts();
        if (player_contacts_kept(index))
            scan_player_contacts(index);
    }
    // A multiplayer game ends once no human participant is left.
    if (multiplayer_outcomes_) {
        const auto next = sim::scenario::advance_abandoned_outcome(
            outcome_state_,
            sim::scenario::deathmatch(state().game),
            sim::scenario::connected_participants(state())
        );
        if (next != sim::scenario::Outcome::ongoing)
            outcome_result_ = next;
    }
}

void Match::run_player_controller(uint8_t player) {
    const auto& record = match_player(*this, player);
    const bool computer = record.in_use != 0 && record.status == OA_PLAYER_STATUS_COMPUTER;
    if (computer) {
        // The watch reads a clock around this computer seat's turn, and
        // around a replay seat's turn in run_player_watch. A null bound is
        // not called. The listener writes no match state, and the turn
        // writes the same state either way. The span closes before the
        // weapon sweep, which is not this seat's turn.
        const SeatTurnWatch turn_watch = seat_turn_watch;

        struct CloseTurnWatch {
            SeatTurnWatch held;
            uint8_t seat;

            ~CloseTurnWatch() {
                if (held.bound != nullptr)
                    held.bound(held.context, seat, true);
            }
        } close_turn{turn_watch, player};

        if (turn_watch.bound != nullptr)
            turn_watch.bound(turn_watch.context, player, false);

        const SeatHooks hooks = seat_hooks_[player];
        const bool played = hooks.play != nullptr && hooks.play(hooks.context, *this, player);
        auto* retarget = enhanced_ != nullptr && enhanced_features_.has(Feature::ai_strike_retarget)
                             ? &enhanced_->ai_retarget
                             : nullptr;
        if (retarget != nullptr) {
            const auto bit = static_cast<uint16_t>(uint16_t(1) << player);
            if (played)
                retarget->builtin_players &= static_cast<uint16_t>(~bit);
            else
                retarget->builtin_players |= bit;
        }
        if (!played) {
            if (retarget != nullptr)
                enhanced_->prepare_ai_retarget(*this, player);

            // Attribution ends with this call, including a callback that unwinds it.
            struct RetargetScope {
                AiRetargetState* state;
                bool previous_dispatch;
                uint8_t previous_player;

                ~RetargetScope() {
                    if (state != nullptr) {
                        state->builtin_dispatch = previous_dispatch;
                        state->builtin_player = previous_player;
                    }
                }
            } scope{
                retarget,
                retarget != nullptr && retarget->builtin_dispatch,
                retarget != nullptr ? retarget->builtin_player : uint8_t(0)
            };

            if (retarget != nullptr) {
                retarget->builtin_dispatch = true;
                retarget->builtin_player = player;
            }
            sim::ai::tick_match_computer_orders(*this, player);
            if (retarget != nullptr) {
                enhanced_->refresh_ai_cohort_targets(*this, player);
                enhanced_->capture_ai_retarget(*this, player);
            }
        }
    }
    sweep_weapon_targets(player, computer);
}

void Match::run_player_watch(uint8_t player) {
    if (player >= watches_.size() || !watches_[player].on)
        return;
    // The player's sight follows its units before the turn reads it, as the
    // match's own sight has followed them through the tick.
    update_watch_sight(player);
    // The same watch as a computer seat's turn. The listener reads a clock
    // and keeps this turn's record lines until the turn returns. A null
    // bound is not called. The listener writes no match state. The span
    // closes before the weapon sweep, which this path does not run.
    const SeatTurnWatch turn_watch = seat_turn_watch;

    struct CloseTurnWatch {
        SeatTurnWatch held;
        uint8_t seat;

        ~CloseTurnWatch() {
            if (held.bound != nullptr)
                held.bound(held.context, seat, true);
        }
    } close_turn{turn_watch, player};

    if (turn_watch.bound != nullptr)
        turn_watch.bound(turn_watch.context, player, false);

    // The watch reads the match and writes nothing the simulation reads, so
    // whether it played is not asked.
    const SeatHooks hooks = seat_hooks_[player];
    if (hooks.play != nullptr)
        (void)hooks.play(hooks.context, *this, player);
}

void Match::watch_player(uint8_t player, bool keep) {
    if (player >= watches_.size()) {
        fault_.note("watched player is outside the ten players");
        return;
    }
    PlayerWatch& held = watches_[player];
    held = PlayerWatch{};
    if (!keep)
        return;
    // Each list has room for every unit slot, as the players' own lists do.
    constexpr std::size_t lists = 3;
    const auto capacity = static_cast<uint32_t>(slots_.size());
    held.slots = std::make_unique<uint16_t[]>(lists * static_cast<std::size_t>(capacity));
    held.sightings.seen = held.slots.get();
    held.sightings.radar = held.sightings.seen + capacity;
    held.sightings.pads = held.sightings.radar + capacity;
    held.sightings.capacity = capacity;
    constexpr uint16_t visibility_rules =
        OA_VISIBILITY_MAPPING | OA_VISIBILITY_LINE_OF_SIGHT | OA_VISIBILITY_ALTITUDE_SIGHT;
    held.rules = static_cast<uint16_t>(
        watch_rules_.value_or(state().game.visibility_flags) & visibility_rules
    );
    start_watch_sight(held, player);
    held.on = true;
    update_watch_sight(player);
}

void Match::set_watch_rules(uint16_t visibility_flags) noexcept {
    watch_rules_ = visibility_flags;
}

bool Match::player_watched(uint8_t player) const noexcept {
    return player < watches_.size() && watches_[player].on;
}

const Match::PlayerWatch* Match::active_watch(uint8_t player) const {
    if (player >= watches_.size() || !watches_[player].on ||
        sim::ai::player_has_controller(state().game.players[player]))
        return nullptr;
    return &watches_[player];
}

Match::SightReadings
Match::watch_readings(const PlayerWatch& followed, uint8_t player) const noexcept {
    // Outside line of sight the watched player reads its own mapped bit.
    return SightReadings{
        followed.sight.coverage,
        followed.sight.player_bits,
        player,
        (followed.rules & sim::visibility_state::update_sight_grid) != 0
    };
}

const sim::detection::Sightings& Match::sightings(uint8_t player) const {
    if (const PlayerWatch* followed = active_watch(player))
        return followed->sightings;
    return sightings_.at(player);
}

std::span<const uint16_t> Match::seat_coverage(uint8_t player) const {
    if (const PlayerWatch* followed = active_watch(player))
        return followed->sight.coverage;
    return player_coverage(player);
}

std::span<const uint16_t> Match::seat_mapped(uint8_t player) const {
    if (const PlayerWatch* followed = active_watch(player))
        return followed->sight.player_bits;
    return sight_.player_bits;
}

bool Match::seat_sees_unit(uint8_t player, uint16_t unit) const {
    if (const PlayerWatch* followed = active_watch(player)) {
        const SightReadings readings = watch_readings(*followed, player);
        return unit_seen(player, unit, &readings, sim::visibility_state::SightReading::simulation);
    }
    return unit_visible(player, unit);
}

bool Match::seat_sees_point(uint8_t player, const std::array<uint32_t, 3>& position) const {
    if (const PlayerWatch* followed = active_watch(player))
        return point_in_readings(
            watch_readings(*followed, player),
            position,
            sim::visibility_state::SightReading::simulation
        );
    return point_visible(player, position);
}

sim::visibility_state::SightTables Match::seat_sight_tables(uint8_t player) const {
    constexpr uint16_t visibility_rules =
        OA_VISIBILITY_MAPPING | OA_VISIBILITY_LINE_OF_SIGHT | OA_VISIBILITY_ALTITUDE_SIGHT;
    sim::visibility_state::SightTables tables{};
    tables.width = sight_.width;
    tables.height = sight_.height;
    tables.masks = input_.sight_masks;
    tables.altitude = input_.altitude_sight ? &*input_.altitude_sight : nullptr;
    tables.visibility_flags =
        static_cast<uint16_t>(state().game.visibility_flags & visibility_rules);
    if (const PlayerWatch* followed = active_watch(player))
        tables.visibility_flags = followed->rules;
    tables.minimum_height_cell = simulation_.sea_level;
    return tables;
}

bool Match::picture_point_seen(
    uint8_t picture, uint8_t viewer, const std::array<uint32_t, 3>& position
) const {
    // Every pass of a watched picture player reads the watch, an ally's pass
    // too: under allied vision the watch already counts the allies' units, so
    // each pass sees the union the allies' own passes see for a computer seat.
    if (const PlayerWatch* followed = active_watch(picture))
        return point_in_readings(
            watch_readings(*followed, picture),
            position,
            sim::visibility_state::SightReading::simulation
        );
    return point_seen_by(viewer, position);
}

bool Match::prepare_search_job(
    sim::unit_spawn::Slot& slot,
    sim::ground_orders::SearchBegin& begin,
    sim::ground_orders::MovementMap*& map
) {
    auto* runtime = ground_runtime(slot.unit_index);
    auto* klass = runtime ? movement_class_map(runtime->movement_class) : nullptr;
    if (!klass)
        return false;
    // The search walks every other unit that has a movement object; the
    // searching unit's own tick reads as the current one there. It walks
    // them only when its projection moves, on its class's first search of a
    // tick, so the tick's later searches of the class gather none.
    occupancy_feed_.clear();
    if (klass->map->projection_moves(begin.current_tick))
        gather_occupancy(slot.unit_index, *klass->map);
    begin.unit_changed_tick = &spatial_units_[slot.unit_index].object_tick;
    begin.occupancy = occupancy_feed_;
    begin.world_width = spatial_.terrain_width;
    begin.world_height = spatial_.terrain_height;
    if (enhanced_features_.has(Feature::credited_fallback_search))
        begin.seed_step_limit = distributed_seed_step_limit;
    map = &*klass->map;
    return true;
}

void Match::EnhancedState::count_crowds(const Match& match) noexcept {
    auto& crowds = crowd_counts;
    const auto grid_size = crowds.columns * static_cast<size_t>(crowds.rows);
    std::fill_n(crowds.units.get(), crowds.grids * grid_size, uint8_t{0});
    for (size_t i = 1; i < match.slots_.size(); ++i) {
        if (!match.movement_[i])
            continue;
        // An aircraft has movement state too, but stands in no ground route.
        const auto& slot = match.slots_[i];
        if (!slot.unit || !slot.unit->type ||
            (slot.unit->type->flags & OA_UNIT_DEF_FLAG_CAN_FLY) != 0)
            continue;
        const auto& unit = match.state().units[i];
        if ((unit.flags & OA_UNIT_FLAG_LIVE) == 0 || unit.attach_parent != 0 ||
            unit.owner_index >= OA_PLAYER_COUNT)
            continue;
        const auto grid = crowds.grid_of[unit.owner_index];
        const int32_t column = (unit.cell_x + 1) / 2, row = (unit.cell_z + 1) / 2;
        if (grid == CrowdCounts::no_grid || column < 0 || row < 0 ||
            static_cast<uint32_t>(column) >= crowds.columns ||
            static_cast<uint32_t>(row) >= crowds.rows)
            continue;
        auto& count = crowds.units
                          [grid * grid_size + static_cast<size_t>(row) * crowds.columns +
                           static_cast<uint32_t>(column)];
        if (count != CrowdCounts::max_count)
            ++count;
    }
    crowds.counted = true;
}

void Match::gather_occupancy(std::size_t searching, const sim::ground_orders::MovementMap& map) {
    // Planning that passes through moving units needs only the units whose
    // refresh reaches the map's far edges, where the whole-map build pads
    // past the edge and a refresh reads it as off the map; the footprint
    // listener (movement_maps.cpp) keeps the same refreshes.
    const bool skip_inside = enhanced_features_.has(Feature::static_interior_refresh_skip);
    const auto stays_inside = [&map](const oa::Unit& unit) {
        // The refresh reaches anchors up to cell + footprint; each needs its
        // footprint, its rim and one cell more inside the map.
        constexpr int64_t edge_band = 2;
        return unit.cell_x >= 0 && unit.cell_z >= 0 && unit.footprint_x > 0 &&
               unit.footprint_z > 0 && map.footprint_x() > 0 && map.footprint_z() > 0 &&
               int64_t{unit.cell_x} + unit.footprint_x + map.footprint_x() + edge_band <=
                   map.width() &&
               int64_t{unit.cell_z} + unit.footprint_z + map.footprint_z() + edge_band <=
                   map.height();
    };
    occupancy_feed_.clear();
    for (std::size_t i = 1; i < slots_.size(); ++i) {
        if (i == searching || !movement_[i])
            continue;
        const auto& unit = state().units[i];
        if (skip_inside && stays_inside(unit))
            continue;
        occupancy_feed_.push_back(
            {sim::ground_orders::occupancy_rectangle(unit),
             spatial_units_[i].object_tick,
             (unit.flags & OA_UNIT_FLAG_LIVE) != 0}
        );
    }
}

void Match::publish_search_route(
    sim::unit_spawn::Slot& slot, std::span<const sim::ground_orders::RoutePoint> route
) {
    auto* runtime = ground_runtime(slot.unit_index);
    if (!runtime || !slot.unit)
        return;
    const bool local_flow = enhanced_ && enhanced_features_.has(Feature::local_flow);
    // A unit held up in traffic whose search finds no way past the
    // parked units round it keeps its route and waits, its order going
    // on, so a patrol caught in a jam does not turn back.
    auto& navigation = runtime->navigation;
    if (route.empty() && settled_units_block(enhanced_features_) && local_flow && navigation.goal &&
        enhanced_->local_flow_heads[slot.unit_index].blocked_ticks >=
            sim::unit_movement::local_flow_retry_ticks &&
        !sim::ground_orders::goal_contains_unit(*navigation.goal, runtime->geometry)) {
        navigation.flags =
            static_cast<uint8_t>(navigation.flags & ~sim::ground_orders::search_pending_flag);
        return;
    }
    std::array<uint8_t, 3> flags{};
    sim::ground_orders::UnitView view{
        *slot.unit,
        runtime->geometry,
        runtime->movement,
        navigation,
        slot.record.attach_parent != 0,
        flags
    };
    const bool unreachable = sim::ground_orders::accept_path(view, route);
    // A replacement route supersedes the old traffic detour even when
    // the destination has not changed. Keep its collision retry clock.
    if (local_flow) {
        enhanced_->local_flow_heads[slot.unit_index].active = false;
        enhanced_->local_flow_heads[slot.unit_index].count = 0;
    }
    if (!unreachable)
        return;
    const auto* goal = runtime->navigation.goal;
    auto* goal_order = goal != nullptr ? goal->order : nullptr;
    if (goal_order == nullptr)
        return;
    if (auto* record = runtime_order(goal_order)) {
        if (record->path_failure_reported)
            return;
        record->path_failure_reported = true;
    }
    emit_event<&EventHooks::path_failed>(state(), slot.unit_index, goal_order->kind);
}

void Match::advance_path_search() {
    if (group_searches_) {
        advance_group_searches();
        return;
    }
    if (enhanced_ && enhanced_->static_passability_memo)
        enhanced_->static_passability_memo->begin_pass();
    // Counted again from unit state when a field first asks in this call.
    if (enhanced_)
        enhanced_->crowd_counts.counted = false;
    // Static fields ignore temporary mobile occupancy. Unknown plots retain
    // the ordinary search's passable classification, so fields reveal no fog.
    sim::ground_orders::FlowSampler flow_sampler{
        this, [](void* c, uint32_t class_index, uint32_t player, int32_t x, int32_t z) -> uint8_t {
            auto& match = *static_cast<Match*>(c);
            if (class_index >= match.movement_classes_.size() || player >= OA_PLAYER_COUNT)
                return 0;
            const auto& klass = match.movement_classes_[class_index];
            if (!klass.map || x < 0 || z < 0 || static_cast<uint32_t>(x) >= klass.map->width() ||
                static_cast<uint32_t>(z) >= klass.map->height())
                return 0;
            auto classifier = klass.record;
            const int32_t sight_x = (classifier.footprint_x >> 2) + (x >> 1);
            const int32_t sight_z = (classifier.footprint_z >> 2) + (z >> 1);
            const auto sight_width = match.spatial_.terrain_width >> 1;
            const auto sight_height = match.spatial_.terrain_height >> 1;
            if (sight_x < 0 || sight_z < 0 || static_cast<uint32_t>(sight_x) >= sight_width ||
                static_cast<uint32_t>(sight_z) >= sight_height)
                return 0;
            const auto index =
                static_cast<std::size_t>(sight_z) * sight_width + static_cast<uint32_t>(sight_x);
            if (index >= match.sight_.player_bits.size())
                return 0;
            if ((match.sight_.player_bits[index] & (1u << player)) == 0)
                return 2;
            // Structures/features still block. Objects with movement state
            // have object_present set and are ignored at revision zero.
            classifier.occupancy_before_tick = 0;
            auto* memo = match.enhanced_ ? match.enhanced_->static_passability_memo.get() : nullptr;
            uint8_t value{};
            if (!memo || !memo->find(class_index, x, z, value)) {
                value = sim::ground_orders::static_flow_passable(classifier, x, z, match.spatial_)
                            ? 1
                            : 0;
                if (memo)
                    memo->remember(class_index, x, z, value);
            }
            if (value == 0 || !settled_units_block(match.enhanced_features_))
                return value;
            // The player's own parked ground units block too: those that
            // have stood still for settled_unit_ticks with no ground goal.
            // A unit just ordered has a goal, so a group does not block its
            // own way out; other players' units tell nothing through fog.
            const auto before = settled_before_tick(match.simulation_.tick);
            for (int32_t row = 0; row < classifier.footprint_z; ++row)
                for (int32_t column = 0; column < classifier.footprint_x; ++column) {
                    const auto plot =
                        static_cast<std::size_t>(z + row) * match.spatial_.terrain_width +
                        static_cast<std::size_t>(x + column);
                    if (plot >= match.spatial_.plots.size())
                        continue;
                    const auto occupant = match.spatial_.plots[plot].ground;
                    if (occupant == sim::spatial_state::no_unit ||
                        occupant >= match.spatial_units_.size() ||
                        occupant >= match.state().unit_slot_count)
                        continue;
                    const auto& spatial = match.spatial_units_[occupant];
                    if (!spatial.object_present || spatial.object_tick >= before ||
                        match.state().units[occupant].owner_index != player)
                        continue;
                    const auto* runtime = match.ground_runtime(occupant);
                    if (runtime && !runtime->navigation.goal)
                        return 0;
                }
            return value;
        }
    };
    // A field goes round its own player's ground units only, so no field
    // tells of units the fog hides.
    if (enhanced_ && enhanced_->crowd_counts.units)
        flow_sampler.ground_units =
            [](void* c, uint32_t player, int32_t column, int32_t row) -> uint32_t {
            auto& match = *static_cast<Match*>(c);
            auto& crowds = match.enhanced_->crowd_counts;
            if (!crowds.counted)
                match.enhanced_->count_crowds(match);
            if (player >= OA_PLAYER_COUNT || crowds.grid_of[player] == CrowdCounts::no_grid ||
                column < 0 || row < 0 || static_cast<uint32_t>(column) >= crowds.columns ||
                static_cast<uint32_t>(row) >= crowds.rows)
                return 0;
            return crowds.units
                [crowds.grid_of[player] * crowds.columns * static_cast<size_t>(crowds.rows) +
                 static_cast<size_t>(row) * crowds.columns + static_cast<uint32_t>(column)];
        };
    const bool shared_routes =
        builds_shared_routes(enhanced_features_) && enhanced_ && enhanced_->shared_routes;
    if (shared_routes)
        enhanced_->shared_routes->advance(
            simulation_.tick, enhanced_->shared_static_revision, flow_sampler
        );
    auto find_slot = [this](sim::simulation_state::Unit& unit) -> sim::unit_spawn::Slot* {
        const auto id = unit.record.id;
        if (id < slots_.size() && slots_[id].unit == &unit)
            return &slots_[id];
        for (auto& s : slots_)
            if (s.unit == &unit)
                return &s;
        return nullptr;
    };

    struct PreferredCandidate {
        sim::simulation_state::Unit* unit{};
        sim::ground_orders::Goal* goal{};
        sim::ground_orders::Goal geometry{};
        uint32_t unit_index{}, generation{}, age{};
        uint16_t stable_id{};
    };

    struct Context {
        Match* match;
        decltype(find_slot)* find;
        const sim::ground_orders::FlowSampler* sampler;
        bool shared_routes;
        bool preferred_searches;
        bool local_flow;
        bool collecting{};
        uint32_t polled_index{};
        std::array<PreferredCandidate, OA_PLAYER_COUNT> candidates{};
        sim::simulation_state::Unit* preferred_dispatch{};
        sim::ground_orders::Goal* preferred_goal{};
    } context{
        this,
        &find_slot,
        &flow_sampler,
        shared_routes,
        shared_routes && enhanced_features_.has(Feature::credited_fallback_search),
        enhanced_ && enhanced_features_.has(Feature::local_flow)
    };

    sim::ground_orders::SearchUnitAccess access;
    access.context = &context;
    access.navigator = [](void* c,
                          sim::simulation_state::Unit& unit) -> sim::ground_orders::Navigation* {
        auto& ctx = *static_cast<Context*>(c);
        auto* slot = (*ctx.find)(unit);
        auto* runtime = slot ? ctx.match->ground_runtime(slot->unit_index) : nullptr;
        if (!runtime || runtime->mirrored_driver || !runtime->movement_class)
            return nullptr;
        auto& navigation = runtime->navigation;
        if (ctx.preferred_dispatch == &unit) {
            ctx.preferred_dispatch = nullptr;
            const auto* goal = ctx.preferred_goal;
            ctx.preferred_goal = nullptr;
            // This credited pick already has a validated fallback from this
            // tick's poll. Exhausted shared credits must not turn a second
            // query into Pending and suppress the admitted ordinary search.
            if (navigation.goal == goal)
                return &navigation;
        }
        const auto* traffic = ctx.shared_routes && ctx.match->enhanced_->local_flow_heads
                                  ? &ctx.match->enhanced_->local_flow_heads[slot->unit_index]
                                  : nullptr;
        if (ctx.shared_routes && navigation.needs_search() && navigation.goal &&
            ctx.match->simulation_.tick >=
                navigation.last_search_tick + sim::ground_orders::search_retry_ticks) {
            auto* klass = ctx.match->movement_class_map(runtime->movement_class);
            if (klass) {
                const auto class_index =
                    static_cast<uint32_t>(klass - ctx.match->movement_classes_.data());
                const sim::ground_orders::FlowContext flow{
                    class_index,
                    unit.record.owner_index,
                    ctx.match->enhanced_->shared_static_revision,
                    0,
                    static_cast<uint32_t>(klass->record.footprint_x),
                    static_cast<uint32_t>(klass->record.footprint_z)
                };
                const bool mature_collision =
                    traffic && traffic->blocked_ticks >= sim::unit_movement::local_flow_retry_ticks;
                std::array<sim::ground_orders::RoutePoint, sim::ground_orders::navigation_capacity>
                    route{};
                uint32_t count{};
                // Where the route leads: the goal, or the nearest point of the
                // unit's own landmass when the goal is out of its reach.
                sim::ground_orders::RoutePoint destination{};
                const auto result = ctx.match->enhanced_->shared_routes->route(
                    flow, unit.record, *navigation.goal, route, count, *ctx.sampler, &destination
                );
                if (result == sim::ground_orders::FlowResult::ready) {
                    // A unit already at the nearest point of its own ground,
                    // its goal out of reach, gets no route there again: it
                    // stops, as when a search finds no way. So does one held
                    // up near it, where others of its group already stand.
                    if (ctx.match->enhanced_features_.has(Feature::nearest_ground_stops)) {
                        const auto& goal = *navigation.goal;
                        const sim::ground_orders::RoutePoint requested{
                            static_cast<int16_t>((goal.cell[0] * 2 + flow.footprint_x) * 8),
                            static_cast<int16_t>((goal.cell[1] * 2 + flow.footprint_z) * 8)
                        };
                        const int32_t to_x =
                            int32_t{destination[0]} - (unit.record.position.x >> 16);
                        const int32_t to_z =
                            int32_t{destination[1]} - (unit.record.position.z >> 16);
                        const auto reach =
                            mature_collision ? nearest_ground_blocked_reach : nearest_ground_reach;
                        if (destination != requested && std::abs(to_x) <= reach &&
                            std::abs(to_z) <= reach) {
                            // Held up short of that point, it waits: its order
                            // goes on, so a patrol does not turn back in traffic.
                            if (std::abs(to_x) > nearest_ground_reach ||
                                std::abs(to_z) > nearest_ground_reach) {
                                navigation.flags = static_cast<uint8_t>(
                                    (navigation.flags &
                                     ~(sim::ground_orders::route_present_flag |
                                       sim::ground_orders::search_pending_flag)) |
                                    sim::ground_orders::route_changed_flag
                                );
                                navigation.last_search_tick = ctx.match->simulation_.tick;
                                ctx.match->enhanced_->local_flow_heads[slot->unit_index].active =
                                    false;
                                ctx.match->enhanced_->local_flow_heads[slot->unit_index].count = 0;
                                return nullptr;
                            }
                            std::array<uint8_t, 3> flags{};
                            sim::ground_orders::UnitView view{
                                unit,
                                runtime->geometry,
                                runtime->movement,
                                navigation,
                                slot->record.attach_parent != 0,
                                flags
                            };
                            (void)sim::ground_orders::accept_path(view, {});
                            navigation.last_search_tick = ctx.match->simulation_.tick;
                            ctx.match->enhanced_->local_flow_heads[slot->unit_index].active = false;
                            ctx.match->enhanced_->local_flow_heads[slot->unit_index].count = 0;
                            return nullptr;
                        }
                    }
                    if (mature_collision) {
                        const bool direct_goal = count == 2 && route[1] == destination;
                        const bool same_route =
                            sim::ground_orders::route_present(navigation) &&
                            navigation.count <= navigation.points.size() &&
                            is_route_prefix(
                                std::span{navigation.points}.first(navigation.count),
                                std::span{route}.first(count)
                            );
                        // A static guide cannot resolve settled traffic by
                        // reinstalling the same route or its clear goal leg.
                        // A real terrain detour remains useful even when its
                        // first wall is farther away than a local traffic probe.
                        if (direct_goal || same_route)
                            return &navigation;
                    }
                    std::array<uint8_t, 3> flags{};
                    sim::ground_orders::UnitView view{
                        unit,
                        runtime->geometry,
                        runtime->movement,
                        navigation,
                        slot->record.attach_parent != 0,
                        flags
                    };
                    // The same publication seam as full A*: route_changed
                    // is picked up by the network's local-player tick hook.
                    (void)sim::ground_orders::accept_path(view, std::span{route}.first(count));
                    // A delivered path gets the ordinary retry interval.
                    // Pending fields keep the previous stamp so their first
                    // usable route can still be picked up promptly.
                    navigation.last_search_tick = ctx.match->simulation_.tick;
                    ctx.match->enhanced_->local_flow_heads[slot->unit_index].active = false;
                    ctx.match->enhanced_->local_flow_heads[slot->unit_index].count = 0;
                    return nullptr;
                }
                // Returning no job lets the cursor visit other units. Do
                // not consume the ordinary search's 60-tick retry stamp.
                if (result == sim::ground_orders::FlowResult::fallback && ctx.collecting &&
                    preferred_search_unit_is_live(unit.record) && traffic &&
                    preferred_fallback_search(
                        navigation, runtime->movement, *traffic, ctx.match->simulation_.tick
                    )) {
                    const auto owner = unit.record.owner_index;
                    const auto* owned = ctx.match->runtime_order(navigation.goal->order);
                    if (owner < ctx.candidates.size() && owned && owned->unit == &unit) {
                        const auto age = ctx.match->simulation_.tick - navigation.last_search_tick;
                        auto& candidate = ctx.candidates[owner];
                        if (!candidate.unit || age > candidate.age ||
                            (age == candidate.age && unit.record.id < candidate.stable_id)) {
                            candidate = {
                                &unit,
                                navigation.goal,
                                *navigation.goal,
                                ctx.polled_index,
                                ctx.match->bridge_->runtime(*slot).instance_generation,
                                age,
                                unit.record.id
                            };
                        }
                    }
                }
                if (result == sim::ground_orders::FlowResult::pending && !mature_collision)
                    return nullptr;
            }
        }
        return &navigation;
    };
    access.prepare = [](void* c,
                        sim::simulation_state::Unit& unit,
                        sim::ground_orders::SearchBegin& begin,
                        sim::ground_orders::MovementMap*& map) {
        auto& ctx = *static_cast<Context*>(c);
        auto* slot = (*ctx.find)(unit);
        const bool prepared = slot && ctx.match->prepare_search_job(*slot, begin, map);
        if (prepared && ctx.match->enhanced_)
            ++ctx.match->enhanced_->counters.full_route_searches;
        return prepared;
    };
    access.publish = [](void* c,
                        sim::simulation_state::Unit& unit,
                        sim::ground_orders::Navigation&,
                        std::span<const sim::ground_orders::RoutePoint> route) {
        auto& ctx = *static_cast<Context*>(c);
        if (auto* slot = (*ctx.find)(unit))
            ctx.match->publish_search_route(*slot, route);
    };
    access.occupancy = [](void* c,
                          sim::simulation_state::Unit& unit,
                          sim::ground_orders::OccupancyRectangle& rectangle,
                          uint32_t& changed_tick) {
        auto& ctx = *static_cast<Context*>(c);
        rectangle = sim::ground_orders::occupancy_rectangle(unit.record);
        if (auto* slot = (*ctx.find)(unit))
            changed_tick = ctx.match->spatial_units_[slot->unit_index].object_tick;
    };
    if (context.preferred_searches)
        access.preferred_unit = [](void* c, uint8_t player, uint32_t tick, uint32_t& index) {
            auto& ctx = *static_cast<Context*>(c);
            if (player >= ctx.candidates.size() || player >= ctx.match->simulation_.players.size())
                return false;
            const auto candidate = ctx.candidates[player];
            ctx.candidates[player] = {};
            auto& units = ctx.match->simulation_.players[player].units;
            if (!candidate.unit || candidate.unit_index >= units.size())
                return false;
            auto& unit = units[candidate.unit_index];
            if (&unit != candidate.unit || unit.record.id != candidate.stable_id ||
                unit.record.owner_index != player || !preferred_search_unit_is_live(unit.record))
                return false;
            auto* slot = (*ctx.find)(unit);
            auto* runtime = slot ? ctx.match->ground_runtime(slot->unit_index) : nullptr;
            if (!runtime || runtime->mirrored_driver || !runtime->movement_class ||
                ctx.match->bridge_->runtime(*slot).instance_generation != candidate.generation ||
                runtime->navigation.goal != candidate.goal ||
                !same_preferred_search_goal(*candidate.goal, candidate.geometry))
                return false;
            const auto* owned = ctx.match->runtime_order(candidate.goal->order);
            if (!ctx.match->enhanced_->local_flow_heads)
                return false;
            const auto& traffic = ctx.match->enhanced_->local_flow_heads[slot->unit_index];
            if (!owned || owned->unit != &unit ||
                !preferred_fallback_search(runtime->navigation, runtime->movement, traffic, tick))
                return false;
            index = candidate.unit_index;
            ctx.preferred_dispatch = &unit;
            ctx.preferred_goal = candidate.goal;
            return true;
        };
    if (shared_routes) {
        auto& scan = enhanced_->shared_route_scan_state;
        uint32_t previous_tick = 0;
        for (size_t byte = 1; byte < scan.size(); ++byte)
            previous_tick |= uint32_t(scan[byte]) << ((byte - 1) * 8);
        if (scan[0] == 0 || previous_tick != simulation_.tick) {
            scan[0] = 1;
            for (size_t byte = 1; byte < scan.size(); ++byte)
                scan[byte] = static_cast<uint8_t>(simulation_.tick >> ((byte - 1) * 8));
            uint32_t active_players = 0;
            std::array<uint8_t, OA_PLAYER_COUNT> active_slots{};
            for (uint8_t player = 0; player < simulation_.players.size(); ++player)
                if (sim::simulation_state::player_slot_active(player, simulation_.players[player]))
                    active_slots[active_players++] = player;
            constexpr uint32_t shared_units_per_tick = 1024;
            const auto per_player = shared_units_per_tick / std::max(active_players, uint32_t{1});
            context.collecting = context.preferred_searches;
            for (uint32_t seat = 0; seat < active_players; ++seat) {
                // Extraction shares a bounded probe budget. Rotate its first
                // claimant so a large army cannot always exhaust it before
                // another player's pending routes are polled.
                const auto player =
                    active_slots[(uint64_t(simulation_.tick) + seat) % active_players];
                auto& record = simulation_.players[player];
                if (record.units.empty())
                    continue;
                // Pending fields must be revisited independently of full A*
                // jobs, whose cursor can take minutes to circle a large army.
                // Tick-derived ranges need no queue or per-unit allocation.
                const auto first = static_cast<size_t>(
                    uint64_t(simulation_.tick) * per_player % record.units.size()
                );
                const auto count = std::min(record.units.size(), size_t(per_player));
                for (size_t offset = 0; offset < count; ++offset) {
                    const auto index = (first + offset) % record.units.size();
                    auto& unit = record.units[index];
                    if (!search_.controller.idle() && search_.controller.active().unit == &unit)
                        continue;
                    if (unit.record.type_index != 0 && unit.record.movement != 0) {
                        context.polled_index = static_cast<uint32_t>(index);
                        (void)access.navigator(access.context, unit);
                    }
                }
            }
            context.collecting = false;
        }
    }
    auto& game = simulation_.record.game;
    const auto player_count = participant_count();
    uint16_t units_per_player = game.pool_units_per_player;
    if (units_per_player == 0)
        units_per_player = game.units_per_player ? game.units_per_player : 1;
    (void)sim::ground_orders::scan_player_jobs(
        search_,
        simulation_.players,
        player_count,
        units_per_player,
        simulation_.tick,
        sight_.player_bits,
        access
    );
}

void Match::toggle_activation(uint16_t index, uint8_t mask) {
    auto& slot = slots_.at(index);
    const bool rests = mask == OA_UNIT_STATE_ACTIVE && metal_maker_resting(index);
    const bool turned_on = !rests && (slot.record.state_flags & mask) == 0;
    if (mask == OA_UNIT_STATE_ACTIVE)
        switch_unit(slot, turned_on);
    else
        set_activation(slot, mask, turned_on);
    report_activation(index, turned_on);
}

uint16_t Match::self_destruct_remaining(uint16_t index) const {
    const auto& unit = units_.at(index);
    const auto* countdown = sim::simulation_state::find_order(unit.orders, self_destruct_kind);
    if (!countdown)
        return 0;
    if (const auto* entry = runtime_order(countdown)) {
        // The second parameter holds the steps left with a marker once
        // counting started; the first is set with the last count.
        const auto steps = static_cast<uint32_t>(entry->attack.retry);
        if (entry->extra.tolerance != 0)
            return 0;
        if (!(steps & self_destruct_countdown_marker))
            return static_cast<uint16_t>(
                (match_unit_def(*this, unit.record).abilities &
                 OA_UNIT_DEF_ABILITY_SELF_DESTRUCT_MASK) >>
                OA_UNIT_DEF_ABILITY_SELF_DESTRUCT_SHIFT
            );
        return static_cast<uint16_t>((steps & ~self_destruct_countdown_marker) + 1u);
    }
    return 0;
}

void Match::toggle_self_destruct(std::span<const uint16_t> units) {
    TickHost host(*this);
    bool cancelled = false;
    for (const auto index : units) {
        auto& unit = units_.at(index);
        if (auto* countdown = sim::simulation_state::find_order(unit.orders, self_destruct_kind)) {
            note_step(sim::simulation_state::remove_order(unit, *countdown, host));
            cancelled = true;
        }
    }
    if (cancelled)
        return;
    for (const auto index : units)
        if (units_.at(index).record.type_index) {
            auto& armed = insert_ground_order(index, self_destruct_kind);
            report_given_order(armed, false, nullptr);
        }
}

bool Match::selectable(uint16_t index) const {
    return sim::simulation_state::unit_selectable(state(), match_unit(*this, index));
}

void Match::install_be_carried(uint16_t child) {
    auto& carried = *slots_.at(child).unit;
    if (!carried.record.attach_parent)
        return;
    TickHost host(*this);
    note_step(sim::simulation_state::clear_orders(carried, false, host));
    insert_ground_order(child, be_carried_kind);
}

void Match::script_attach_unit(uint16_t carrier, int32_t target, int32_t piece, int32_t mode) {
    const auto child = static_cast<uint16_t>(target);
    if (child == 0 || child >= slots_.size() || !slots_[child].unit)
        return;
    const auto& carried = match_unit(*this, child);
    const auto parent = link_parent(carried);
    if (!(carried.flags & live_unit_flag) || (parent != 0 && parent != carrier))
        return;
    set_carry_link(child, carrier, static_cast<int8_t>(piece), static_cast<uint8_t>(mode));
}

void Match::script_drop_unit(uint16_t carrier, int32_t target) {
    const auto child = static_cast<uint16_t>(target);
    if (child == 0 || child >= slots_.size() || !slots_[child].unit)
        return;
    const auto& carried = match_unit(*this, child);
    if (!(carried.flags & live_unit_flag) || link_parent(carried) != carrier)
        return;
    if (!site_clear_for(carried.type_index, carried.cell_x, carried.cell_z, child, 1))
        return;
    set_carry_link(child, 0, -1, 1);
}

void Match::finalize_attachment(uint16_t index) {
    auto& u = units_.at(index);
    if ((u.flags & OA_UNIT_FLAG_SELECTED) && !selectable(index)) {
        u.flags &= ~OA_UNIT_FLAG_SELECTED;
        selection_.panel_unit_id = 0;
        selection_.frame_flags |= OA_FRAME_FLAG_REFRESH_ORDER_PANEL;
    }
}

namespace {
// The multiplayer hook names the record by its type and takes only its payload.
constexpr unit_events::CarryRules carry_rules{
    .record_type = carry_link_record_type,
    .live = live_unit_flag,
    .building = building_unit_flag,
    .without_piece = attached_without_piece,
    .detach_missing_parent = false,
};
} // namespace

struct Match::CarryAccess {
    Match& match;
    static constexpr uint32_t movement_layer_mask = 3;
    static constexpr bool stop_on_detach = false;
    static constexpr bool link_sounds = false;

    /// Returns a present slot, leaving slot zero reserved for a drop.
    oa::Unit* find(uint16_t slot) {
        if (!slot || slot >= match.slots_.size() || !match.slots_[slot].unit)
            return nullptr;
        return &match_unit(match, slot);
    }

    /// Reads the slot count that bounds the sibling walk.
    uint32_t size() const { return match.state().unit_slot_count; }

    /// Opens a slot already checked against the pool.
    oa::Unit& unit(uint16_t slot) { return match.state().units[slot]; }

    /// Reads the carrier as a slot.
    static uint16_t parent(const oa::Unit& u) { return link_parent(u); }

    /// Reads the head as a slot.
    static uint16_t first(const oa::Unit& u) { return link_first_child(u); }

    /// Reads the sibling as a slot.
    static uint16_t next(const oa::Unit& u) { return link_next(u); }

    /// Reads the head for a splice.
    static oa_ref32 first_ref(const oa::Unit& u) { return u.attach_first_child; }

    /// Reads the sibling for a splice.
    static oa_ref32 next_ref(const oa::Unit& u) { return u.attach_next; }

    /// Encodes a new head.
    static oa_ref32 reference(uint16_t slot) { return oa::oa_unit_ref_from_slot(slot); }

    /// Sets the carrier by slot.
    static void set_parent(oa::Unit& u, uint16_t slot) { set_link_parent(u, slot); }

    /// Replaces a head by reference.
    static void set_first(oa::Unit& u, oa_ref32 ref) { u.attach_first_child = ref; }

    /// Replaces a sibling by reference.
    static void set_next(oa::Unit& u, oa_ref32 ref) { u.attach_next = ref; }

    /// Shares a locally requested change before touching the lists.
    void share(unit_events::CarryLink link) {
        auto& hooks = match.multiplayer;
        if (hooks.carry_link_changed)
            hooks.carry_link_changed(hooks.context, link.child, link.parent, link.piece, link.mode);
    }

    /// Applies the already accepted local request.
    void apply(unit_events::CarryLink link, uint32_t) {
        unit_events::link_carried_unit(*this, link, carry_rules, false);
    }

    /// Drops cached targets before changing membership.
    void begin() { match.invalidate_target_query_extras(); }

    /// Reports a broken chain to the match.
    void fault(const char* reason) { match.fault_.note(reason); }

    /// Leaves the bucket link intact if the unit names an invalid bucket.
    sim::spatial_state::Bucket* bucket_for(sim::spatial_state::Unit& projected) {
        if (!projected.bucket)
            return &match.spatial_.outside_bucket;
        if (*projected.bucket >= match.spatial_.buckets.size()) {
            fault("attachment bucket outside world");
            return nullptr;
        }
        return &match.spatial_.buckets[*projected.bucket];
    }

    /// Removes a free unit from its spatial bucket.
    void remove(uint16_t child) {
        auto& projected = match.begin_spatial_change(match.slots_[child]);
        auto* bucket = projected.bucket_linked ? bucket_for(projected) : nullptr;
        if (bucket && sim::spatial_state::bucket_unlink(*bucket, projected, match.spatial_) ==
                          sim::spatial_state::Error::none)
            projected.bucket_linked = false;
        match.end_spatial_change(true);
    }

    /// Puts a dropped unit at the front of its bucket.
    void insert(uint16_t child) {
        auto& projected = match.begin_spatial_change(match.slots_[child]);
        if (auto* bucket = bucket_for(projected)) {
            sim::spatial_state::bucket_push_front(*bucket, projected);
            projected.bucket_linked = true;
        }
        match.end_spatial_change(true);
    }

    /// Returns the movement object if the child has one.
    sim::unit_movement::Movement* motion(uint16_t child) {
        auto* runtime = match.ground_runtime(child);
        return runtime ? &runtime->movement : nullptr;
    }

    /// Checks which machine runs the child's orders.
    bool local(uint16_t child) {
        return sim::simulation_state::locally_simulated(*match.slots_[child].unit);
    }

    /// Tests whether landing on the parent preserves the child's orders.
    bool air_base(uint16_t slot) {
        return match_unit_def(match, unit(slot)).flags & OA_UNIT_DEF_FLAG_IS_AIRBASE;
    }

    /// Installs BeCarried in place of the child's orders.
    void carried(uint16_t child) { match.install_be_carried(child); }

    /// Tells the other transports loading the child that it is taken
    /// (transport.single-pickup-claim).
    ///
    /// Only a pickup at the head of its transport's queue that waits for the
    /// loss of its target hears it; one queued for later stays.
    ///
    /// @param child slot of the unit just attached
    /// @param carrier slot of the transport that has it
    void wake_rival_pickups(uint16_t child, uint16_t carrier) {
        constexpr uint32_t target_lost_event = 0x08;
        auto* const* head = match.observer_head(*match.slots_[child].unit);
        if (head == nullptr)
            return;
        const auto* taker = match.slots_[carrier].unit;
        for (auto* entry = *head; entry != nullptr; entry = entry->observer_next) {
            auto& order = entry->order;
            const bool loads = order.kind == vtol_pickup_kind || order.kind == ground_pickup_kind;
            if (loads && entry->unit != nullptr && entry->unit != taker &&
                entry->unit->primary == &order && (order.wait_events & target_lost_event) != 0)
                order.raised_events |= target_lost_event;
        }
    }

    /// Takes the pitch and roll of its transport off a unit set down on the
    /// ground or the sea (transport.unload-level).
    ///
    /// @param child slot of the unit just let go
    void level(uint16_t child) {
        auto* runtime = match.ground_runtime(child);
        if (runtime == nullptr ||
            (runtime->movement.flags & movement_layer_mask) != sim::air::layer_ground)
            return;
        auto& unit = match_unit(match, child);
        unit.bank = 0;
        unit.pitch = 0;
        runtime->geometry.pitch = 0;
    }

    /// Numbers a unit taken aboard and forgets one set down
    /// (orders.group-transport).
    ///
    /// @param child slot of the unit
    /// @param carrier slot of the transport that has it, 0 for none
    void log_pickup(uint16_t child, uint16_t carrier) {
        auto& log = match.transport_orders_.log;
        auto& entry = match.runtime_state(child).transport_log;
        if (carrier == 0) {
            log.note_detached(entry);
            return;
        }
        // Only a transport on the ground or the sea moves its cargo from the
        // crane to the deck.
        const bool flies = (match_unit_def(match, match_unit(match, carrier)).flags &
                            OA_UNIT_DEF_FLAG_CAN_FLY) != 0;
        log.note_attached(entry, carrier, !flies);
    }

    /// Applies the transport rules, updates selection, then reports the
    /// carrier left before the one joined.
    void finish(uint16_t child, uint16_t old, uint16_t carrier) {
        const auto& rules = match.rules().transport;
        if (match.rules().orders.group_transport.enabled)
            log_pickup(child, carrier);
        if (carrier != 0 && rules.single_pickup_claim.enabled)
            wake_rival_pickups(child, carrier);
        if (carrier == 0 && old != 0 && rules.unload_level.enabled)
            level(child);
        match.finalize_attachment(child);
        if (old != 0 && old != carrier)
            match.emit_event<&EventHooks::unit_carried>(match.state(), child, old, false);
        if (carrier != 0 && carrier != old)
            match.emit_event<&EventHooks::unit_carried>(match.state(), child, carrier, true);
    }
};

void Match::set_carry_link(uint16_t child, uint16_t parent, int8_t piece, uint8_t mode) {
    CarryAccess access{*this};
    unit_events::set_carry_link(access, carry_rules, child, parent, piece, mode, false);
}

void Match::apply_carry_link(uint16_t child, uint16_t parent, int8_t piece, uint8_t mode) {
    CarryAccess access{*this};
    unit_events::apply_carry_link(
        access, {carry_rules.record_type, child, parent, piece, mode}, carry_rules, false
    );
}

} // namespace oa::sim::match_runtime
