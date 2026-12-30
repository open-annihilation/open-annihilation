// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation's answers for the brain in one seat. The units, players
// and resources are the ones the match's own computer player reads.

#include "oa/sim/match_brains/detail/match_seat_hooks.hpp"

#include "oa/sim/brains/detail/handles_internal.hpp"
#include "oa/sim/match_brains/detail/match_internal.hpp"
#include "oa/sim/brains/detail/sight.hpp"
#include "oa/sim/detection.hpp"
#include "oa/sim/simulation_state.hpp"
#include "oa/sim/visibility_state.hpp"

#include "oa/core/player_setup.h"
#include "oa/core/unit_def.h"
#include "oa/core/world.h"
#include "oa/data/unit_definitions.hpp"
#include "oa/sim/ai.hpp"
#include "oa/sim/match_runtime.hpp"

#include <cstddef>
#include <cstdint>
#include <exception>
#include <string_view>

namespace oa::sim::brains {
namespace {

Seat& seat_in(void* context) noexcept {
    return *static_cast<Seat*>(context);
}

oa::World& world_in(void* context) noexcept {
    return *seat_world(seat_in(context));
}

/// The host a computer player acts through, and the context of its calls.
sim::ai::ComputerHost& host_in(void* context) noexcept {
    return seat_in(context).binding->calls.host;
}

/// A text of a fixed length that may lack its end mark.
std::string_view packed(const char* text, std::size_t room) noexcept {
    std::size_t length = 0;
    while (length < room && text[length] != '\0')
        ++length;
    return {text, length};
}

UnitStanding standing_in_world(const Seat& seat, oa::World& world, uint16_t slot, bool current) {
    if (current) {
        const oa::Unit* unit = oa::world_unit_at(&world, slot);
        return unit->owner_index == seat.player ? UnitStanding::own : UnitStanding::other;
    }
    uint32_t span = 0;
    const oa::Unit* first = oa::world_player_units(&world, &world.game.players[seat.player], &span);
    if (first == nullptr || span == 0)
        return UnitStanding::absent;
    const uint32_t begin = first->id;
    return slot >= begin && slot < begin + span ? UnitStanding::gone : UnitStanding::absent;
}

UnitStanding match_standing(void* context, uint16_t slot, uint32_t generation) {
    const Seat& seat = seat_in(context);
    return standing_in_world(
        seat, seat.match->state(), slot, unit_current(*seat.match, {slot, generation})
    );
}

UnitStanding world_standing(void* context, uint16_t slot, uint32_t generation) {
    oa::World& world = world_in(context);
    const oa::Unit* unit = oa::world_unit_at(&world, slot);
    const bool current =
        generation == 0 && slot < world.unit_slot_count && unit != nullptr && unit->type_index != 0;
    return standing_in_world(seat_in(context), world, slot, current);
}

uint32_t match_generation(void* context, uint16_t slot) {
    return unit_generation(*seat_in(context).match, slot);
}

/// Whether the type hides its damage from this seat.
bool damage_hidden(const Seat& seat, const oa::Unit& unit, const oa::UnitDef* def) noexcept {
    if (seat.full_awareness || unit.owner_index == seat.player || def == nullptr)
        return false;
    return (def->flags & OA_UNIT_DEF_FLAG_HIDE_DAMAGE) != 0;
}

constexpr std::string_view move_orders[] = {"hold", "manoeuvre", "roam", {}};
constexpr std::string_view fire_orders[] = {"hold", "return", "at_will", {}};

void set_whole(UnitValue* out, int64_t value) noexcept {
    out->kind = UnitValue::Kind::whole;
    out->whole = value;
}

void set_truth(UnitValue* out, bool value) noexcept {
    out->kind = UnitValue::Kind::truth;
    out->whole = value ? 1 : 0;
}

void set_fixed(UnitValue* out, oa_fixed value) noexcept {
    out->kind = UnitValue::Kind::fixed;
    out->whole = value;
}

void set_text(UnitValue* out, std::string_view text) noexcept {
    if (text.data() == nullptr)
        return;
    out->kind = UnitValue::Kind::text;
    out->text = text;
}

void read_field(void* context, uint16_t slot, UnitField field, UnitValue* out) {
    const Seat& seat = seat_in(context);
    oa::World& world = world_in(context);
    const oa::Unit* unit = oa::world_unit_at(&world, slot);
    if (unit == nullptr)
        return;
    switch (field) {
    case UnitField::owner:
        return set_whole(out, unit->owner_index);
    case UnitField::type_index:
        return set_whole(out, unit->type_index);
    case UnitField::type_name:
        if (const oa::UnitDef* def = oa::world_unit_def_of(&world, unit))
            set_text(out, packed(def->unit_name, sizeof def->unit_name));
        return;
    case UnitField::x:
        return set_fixed(out, unit->position.x);
    case UnitField::y:
        return set_fixed(out, unit->position.y);
    case UnitField::z:
        return set_fixed(out, unit->position.z);
    case UnitField::position:
        out->kind = UnitValue::Kind::place;
        out->place = unit->position;
        return;
    case UnitField::heading:
        return set_whole(out, unit->heading);
    case UnitField::health:
        if (!damage_hidden(seat, *unit, oa::world_unit_def_of(&world, unit)))
            set_whole(out, unit->health);
        return;
    case UnitField::health_percent:
        if (!damage_hidden(seat, *unit, oa::world_unit_def_of(&world, unit)))
            set_whole(out, unit->health_percent);
        return;
    case UnitField::max_health:
        if (const oa::UnitDef* def = oa::world_unit_def_of(&world, unit))
            set_whole(out, def->max_damage);
        return;
    case UnitField::build_remaining:
        out->kind = UnitValue::Kind::number;
        out->number = replay_reports_complete(seat, *unit) ? 0.0F : unit->build_remaining;
        return;
    case UnitField::finished: {
        const float left = replay_reports_complete(seat, *unit) ? 0.0F : unit->build_remaining;
        return set_truth(out, !(left < 0.0F) && !(left > 0.0F));
    }
    case UnitField::building:
        return set_truth(out, (unit->flags & OA_UNIT_FLAG_BUILDING) != 0);
    case UnitField::armed:
        return set_truth(out, (unit->flags & OA_UNIT_FLAG_HAS_WEAPONS) != 0);
    case UnitField::selectable:
        return set_truth(out, (unit->flags & OA_UNIT_FLAG_SELECTABLE) != 0);
    case UnitField::live:
        return set_truth(out, oa::unit_is_live_target(unit->flags));
    case UnitField::dying:
        return set_truth(out, (unit->flags & OA_UNIT_FLAG_DEATH_PENDING) != 0);
    case UnitField::active:
        return set_truth(out, (unit->state_flags & OA_UNIT_STATE_ACTIVE) != 0);
    case UnitField::cloaked:
        return set_truth(out, (unit->state_flags & OA_UNIT_STATE_CLOAKED) != 0);
    case UnitField::mobile:
        return set_truth(out, unit->movement != 0);
    case UnitField::squad:
        if (!seat.binding->calls.unit_squad)
            return set_whole(out, unit->squad);
        try {
            set_whole(out, seat.binding->calls.unit_squad(&host_in(context), slot));
        } catch (const std::exception&) {
            // The field stays nil.
        }
        return;
    case UnitField::move_order:
        return set_text(
            out,
            move_orders
                [(unit->flags & OA_UNIT_FLAG_MOVE_ORDER_MASK) >> OA_UNIT_FLAG_MOVE_ORDER_SHIFT]
        );
    case UnitField::fire_order:
        return set_text(
            out,
            fire_orders
                [(unit->flags & OA_UNIT_FLAG_FIRE_ORDER_MASK) >> OA_UNIT_FLAG_FIRE_ORDER_SHIFT]
        );
    case UnitField::kills:
        return set_whole(out, unit->veteran_level);
    case UnitField::monarch:
        return;
    }
}

bool read_place(void* context, uint16_t slot, oa::FixedVec3* out) {
    const oa::Unit* unit = oa::world_unit_at(&world_in(context), slot);
    if (unit != nullptr)
        *out = unit->position;
    return unit != nullptr;
}

uint32_t list_own_units(void* context, uint16_t* out, uint32_t room) {
    oa::World& world = world_in(context);
    uint32_t span = 0;
    const oa::Unit* first =
        oa::world_player_units(&world, &world.game.players[seat_in(context).player], &span);
    if (first == nullptr)
        return 0;
    uint32_t written = 0;
    for (uint32_t step = 0; step < span && written < room; ++step) {
        if (first[step].type_index == 0)
            continue;
        // The handle names the record's place in the table. Unit.id is that
        // place once a world is initialised, and a cleared id must not send
        // the squad sort's stance write to slot 0.
        const uint32_t slot = oa::world_unit_slot(&world, &first[step]);
        if (slot <= 65535u)
            out[written++] = static_cast<uint16_t>(slot);
    }
    return written;
}

/// The match keeps the count in Player.unit_count, raised as a unit takes a
/// slot and lowered as its slot is freed, so it is the slots a walk would find.
uint32_t match_unit_count(void* context) {
    return world_in(context).game.players[seat_in(context).player].unit_count;
}

/// Nothing keeps the count of a bare world.
uint32_t world_unit_count(void* context) {
    oa::World& world = world_in(context);
    uint32_t span = 0;
    const oa::Unit* first =
        oa::world_player_units(&world, &world.game.players[seat_in(context).player], &span);
    uint32_t found = 0;
    for (uint32_t step = 0; first != nullptr && step < span; ++step)
        found += first[step].type_index != 0 ? 1 : 0;
    return found;
}

bool read_unit_changes(void* context, UnitChanges* out) {
    const oa::World& world = world_in(context);
    const oa::Player& player = world.game.players[seat_in(context).player];
    *out = {world.game.tick, player.units_created, player.unit_count, world.unit_def_count};
    return true;
}

uint32_t count_own_types(void* context, uint32_t* by_type, uint32_t types) {
    oa::World& world = world_in(context);
    uint32_t span = 0;
    const oa::Unit* first =
        oa::world_player_units(&world, &world.game.players[seat_in(context).player], &span);
    for (uint32_t step = 0; first != nullptr && step < span; ++step) {
        const uint16_t type = first[step].type_index;
        if (type != 0 && type < types)
            ++by_type[type];
    }
    return span;
}

bool read_type_category(void* context, uint16_t type, uint32_t index, std::string_view* out) {
    const auto* definition = seat_in(context).match->unit_definition(type);
    if (definition == nullptr || index >= definition->categories.size())
        return false;
    *out = definition->categories[index];
    return true;
}

/// The match lays out each player's units once, Game.units_per_player slots
/// apiece, and a unit is made only in a free slot of its owner's range. That is
/// 3.1c's limit, or Enhanced Mode's larger one.
bool read_unit_limit(void* context, int32_t* out) {
    *out = world_in(context).game.units_per_player;
    return true;
}

bool read_tick(void* context, uint32_t* out) {
    *out = world_in(context).game.tick;
    return true;
}

bool world_player(void* context, uint8_t player, PlayerRow* out) {
    const oa::Player& record = world_in(context).game.players[player];
    out->in_use = record.in_use != 0;
    out->computer = record.status == OA_PLAYER_STATUS_COMPUTER;
    out->alive = record.unit_count > 0;
    out->name = packed(record.name, sizeof record.name);
    if (record.team != OA_PLAYER_NO_TEAM)
        out->team = record.team;
    return true;
}

bool match_player(void* context, uint8_t player, PlayerRow* out) {
    world_player(context, player, out);
    out->has_start = true;
    const oa::World& world = world_in(context);
    const oa::PlayerSetupInfo* info = oa::world_player_info(&world, &world.game.players[player]);
    if (info == nullptr)
        return true;
    out->watching = (info->options & OA_SETUP_OPTION_WATCHER) != 0;
    out->side = info->side;
    out->colour = info->color;
    if (const oa::Side* side = oa::world_side(&world, info->side))
        out->side_name = packed(side->name, sizeof side->name);
    return true;
}

bool read_allied(void* context, uint8_t player, uint8_t other, bool* out) {
    const sim::ai::ComputerHost& host = host_in(context);
    const auto& seat = seat_in(context);
    if (!seat.match)
        return false;
    try {
        *out = host.allied && player == seat.player ? host.allied(host.context, player, other)
                                                    : seat.match->allied(player, other);
        return true;
    } catch (...) {
        return false;
    }
}

void fill_resources(void* context, ResourceAmount* out) {
    const oa::Player& player = world_in(context).game.players[seat_in(context).player];
    out[0] = {
        .name = "metal",
        .stored = player.metal,
        .storage = player.metal_storage,
        .produced = player.metal_produced,
        .requested = player.metal_requested,
        .surplus = oa::player_metal_surplus(&player),
        .known = true,
    };
    out[1] = {
        .name = "energy",
        .stored = player.energy,
        .storage = player.energy_storage,
        .produced = player.energy_produced,
        .requested = player.energy_requested,
        .surplus = oa::player_energy_surplus(&player),
        .known = true,
    };
}

int32_t read_resources(void* context, ResourceAmount* out, int32_t room) {
    const Seat& seat = seat_in(context);
    if (seat.binding->calls.resources && seat.interface_version >= interface_version_list)
        return seat.binding->calls.resources(&host_in(context), seat.player, out, room);
    if (room < 2)
        return 0;
    fill_resources(context, out);
    if (!seat.match)
        return 2;
    // A replay seat reads the rates the recording's totals give.
    const match_runtime::SettledSpending spent =
        seat.replay_seat
            ? match_runtime::
                  SettledSpending{seat.replay_economy.energy_spent, seat.replay_economy.metal_spent}
            : seat.match->settled_spending(seat.player);
    out[0].spent = spent.metal;
    out[1].spent = spent.energy;
    out[0].spent_known = out[1].spent_known = true;
    return 2;
}

bool read_knowledge(void* context, Knowledge* out) {
    const Seat& seat = seat_in(context);
    if (seat.binding->calls.knowledge == nullptr)
        return false;
    try {
        const sim::ai::ComputerKnowledge* knowledge =
            seat.binding->calls.knowledge(&host_in(context), seat.player, &out->tick);
        if (knowledge == nullptr)
            return false;
        out->builders = knowledge->builder_count;
        out->base = knowledge->base_position;
        out->owned = knowledge->owned_counts;
        out->types = world_in(context).unit_def_count;
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

bool read_builds_held(void* context, uint32_t* out) {
    const Seat& seat = seat_in(context);
    if (seat.binding->calls.builds_held_until == nullptr)
        return false;
    try {
        *out = seat.binding->calls.builds_held_until(&host_in(context), seat.player);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

bool read_squad_size(void* context, uint32_t squad, uint32_t* out) {
    const sim::ai::ComputerHost& host = host_in(context);
    try {
        if (!host.squad_size) {
            const Seat& seat = seat_in(context);
            if (seat.match)
                *out = static_cast<uint32_t>(seat.match->squad_members(seat.player, squad).size());
            return true;
        }
        *out = host.squad_size(
            host.context, seat_in(context).player, static_cast<sim::ai::Squad>(squad)
        );
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

/// Whether a unit of squad 0 still counts as one.
bool settled_in_no_squad(void* context, uint16_t slot) {
    const oa::Unit* unit = oa::world_unit_at(&world_in(context), slot);
    if (unit == nullptr || unit->type_index == 0 || !oa::unit_is_live_target(unit->flags))
        return false;
    if (!seat_in(context).binding->calls.unit_squad)
        return unit->squad == 0;
    try {
        return seat_in(context).binding->calls.unit_squad(&host_in(context), slot) == 0;
    } catch (...) {
        return false;
    }
}

bool read_squad_members(
    void* context, uint32_t squad, bool settled, uint16_t* out, uint32_t room, uint32_t* used
) {
    const sim::ai::ComputerHost& host = host_in(context);
    const uint8_t player = seat_in(context).player;
    const auto named = static_cast<sim::ai::Squad>(squad);
    try {
        if (!host.squad_size || !host.squad_member) {
            if (auto* match = seat_in(context).match) {
                for (const uint16_t member : match->squad_members(player, squad)) {
                    if (*used >= room)
                        break;
                    if (!settled || squad != 0 || settled_in_no_squad(context, member))
                        out[(*used)++] = member;
                }
            }
            return true;
        }
        const uint32_t count = host.squad_size(host.context, player, named);
        for (uint32_t index = 0; index < count && *used < room; ++index) {
            const uint16_t member = host.squad_member(host.context, player, named, index);
            if (!settled || squad != 0 || settled_in_no_squad(context, member))
                out[(*used)++] = member;
        }
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

bool write_squad(void* context, uint16_t slot, uint32_t squad) {
    const sim::ai::ComputerHost& host = host_in(context);
    try {
        if (!host.set_squad) {
            auto* match = seat_in(context).match;
            if (!match)
                return false;
            match->set_unit_squad(slot, squad);
            return true;
        }
        host.set_squad(host.context, slot, static_cast<sim::ai::Squad>(squad));
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

SeenUnits read_sightings(void* context) {
    const Seat& seat = seat_in(context);
    const auto& host = host_in(context);
    try {
        const auto* list = host.sightings ? host.sightings(host.context, seat.player)
                           : seat.match   ? &seat.match->sightings(seat.player)
                                          : nullptr;
        if (list)
            return {list->seen, list->seen_count, list->refreshed_tick, true};
    } catch (...) {
    }
    return {};
}

bool sees_slot(void* context, uint16_t slot, bool field_read) {
    const Seat& seat = seat_in(context);
    const auto& host = host_in(context);
    try {
        if (seat.match && (field_read || !host.unit_visible))
            return seat.match->seat_sees_unit(seat.player, slot);
        if (host.unit_visible && host.unit_visible(host.context, seat.player, slot))
            return true;
        if (!seat.match) {
            const auto list = read_sightings(context);
            for (uint32_t i = 0; list.seen && i < list.seen_count; ++i)
                if (list.seen[i] == slot)
                    return true;
        }
    } catch (...) {
        return false;
    }
    return false;
}

bool sees_place(void* context, const oa::FixedVec3& at) {
    const Seat& seat = seat_in(context);
    const auto& host = host_in(context);
    try {
        if (host.point_visible)
            return host.point_visible(host.context, seat.player, &at);
        return seat.match && seat.match->seat_sees_point(
                                 seat.player,
                                 {static_cast<uint32_t>(at.x),
                                  static_cast<uint32_t>(at.y),
                                  static_cast<uint32_t>(at.z)}
                             );
    } catch (...) {
        return false;
    }
}

bool nearest_slot(
    void* context, int32_t x, int32_t z, bool widened, bool skip_submerged, uint16_t* out
) {
    const auto* seat = &seat_in(context);
    if (seat->binding->calls.nearest_enemy) {
        try {
            return seat->binding->calls.nearest_enemy(
                &host_in(context), seat->player, x, z, widened, skip_submerged, out
            );
        } catch (...) {
            return false;
        }
    }
    if (!seat->match)
        return false;
    sim::simulation_state::CandidateFilter filter{};
    filter.widened_flags = widened;
    filter.skip_submerged = skip_submerged;
    uint8_t relation[OA_PLAYER_COUNT + 1]{};
    for (uint8_t player = 0; player < OA_PLAYER_COUNT; ++player) {
        const bool allied = seat->match->allied(seat->player, player);
        relation[player] = allied ? static_cast<uint8_t>(1) : static_cast<uint8_t>(0);
    }
    relation[OA_PLAYER_COUNT] = static_cast<uint8_t>(1);
    oa::Unit* found =
        sim::simulation_state::nearest_candidate_unit(seat->match->state(), relation, x, z, filter);
    if (!found)
        return false;
    const uint32_t slot = oa::world_unit_slot(&seat->match->state(), found);
    if (slot > 65535u)
        return false;
    *out = static_cast<uint16_t>(slot);
    return true;
}

bool read_contact(void* context, uint16_t slot, uint8_t picture, ContactEntry* out) {
    const Seat& seat = seat_in(context);
    if ((picture & (sim::detection::picture_radar | sim::detection::picture_sonar)) == 0)
        return false;
    const oa::World& world = seat.match->state();
    if (slot >= world.unit_slot_count)
        return false;
    const oa::Unit& unit = world.units[slot];
    if (unit.type_index == 0 || !oa::unit_is_live_target(unit.flags))
        return false;
    if (unit.owner_index >= OA_PLAYER_COUNT)
        return false;
    if (seat.match->allied(seat.player, unit.owner_index))
        return false;
    if (out != nullptr) {
        out->unit = static_cast<uint16_t>(slot);
        out->generation = unit_generation(*seat.match, static_cast<uint16_t>(slot));
        out->sonar = (picture & sim::detection::picture_sonar) != 0;
        out->radar = (picture & sim::detection::picture_radar) != 0;
    }
    return true;
}

bool read_grid_cell(void* context, std::size_t cell, bool explored) {
    const auto& seat = seat_in(context);
    if (!explored) {
        const auto coverage = seat.match->seat_coverage(seat.player);
        return cell < coverage.size() &&
               sim::visibility_state::count_in_sight(
                   coverage[cell], sim::visibility_state::SightReading::simulation
               );
    }
    const auto mapped = seat.match->seat_mapped(seat.player);
    const auto mask = static_cast<uint16_t>(uint16_t{1} << seat.player);
    return cell < mapped.size() && (mapped[cell] & mask) != 0;
}

} // namespace

SeatHooks world_seat_hooks(Seat& seat) noexcept {
    SeatHooks hooks = unanswered_seat_hooks(&seat, "Total Annihilation");
    bind_match_handles(hooks);
    hooks.section = [](void* context, const char* name) {
        auto& calls = seat_in(context).binding->calls;
        if (calls.section)
            calls.section(&calls.host, name);
    };
    if (seat.match || seat.binding->calls.host.random)
        hooks.random = [](void* context, uint32_t bound) {
            auto& host = host_in(context);
            return host.random(host.context, bound);
        };
    hooks.set_tick = [](void* context, uint32_t turn) { world_in(context).game.tick = turn; };
    bind_match_orders(hooks);
    bind_match_profile(hooks, seat);
    bind_match_definitions(hooks);
    bind_match_sites(hooks);
    bind_match_unit_sets(hooks);
    bind_match_grids(hooks);
    bind_match_map(hooks);
    hooks.sightings = read_sightings;
    hooks.sees_unit = sees_slot;
    hooks.sees_point = sees_place;
    hooks.nearest = nearest_slot;
    hooks.raw_sighting = [](void* context, uint16_t slot, uint16_t* type, oa::FixedVec3* place) {
        if (const auto* unit = oa::world_unit_at(&world_in(context), slot)) {
            *type = unit->type_index;
            *place = unit->position;
        }
        return true;
    };
    hooks.unit_standing = world_standing;
    hooks.unit_field = read_field;
    hooks.unit_place = read_place;
    hooks.own_units = list_own_units;
    hooks.unit_count = world_unit_count;
    hooks.match_tick = read_tick;
    hooks.player = world_player;
    hooks.allied = read_allied;
    hooks.resources = read_resources;
    hooks.knowledge = read_knowledge;
    hooks.builds_held_until = read_builds_held;
    hooks.squad_size = read_squad_size;
    hooks.squad_members = read_squad_members;
    hooks.set_squad = write_squad;
    return hooks;
}

SeatHooks match_seat_hooks(Seat& seat) noexcept {
    SeatHooks hooks = world_seat_hooks(seat);
    hooks.seed = seat.match->random_seed();
    hooks.say = match_say;
    hooks.release = shadow_release;
    hooks.prints = note_prints;
    hooks.line = note_line;
    hooks.instructions = note_call_instructions;
    hooks.begin_turn = log_begin_turn;
    hooks.end_turn = log_end_turn;
    hooks.call = log_call;
    hooks.debug = log_debug;
    hooks.pause = log_pause;
    hooks.integer = log_own_integer;
    hooks.floating = log_own_float;
    hooks.log = seat_log_hooks;
    hooks.stream_ready = shadow_stream_ready;
    hooks.setup_draw = shadow_note_setup_draw;
    hooks.counts_refused_assignments = true;
    hooks.grid_cell = read_grid_cell;
    hooks.grid_size = [](void* context) {
        const auto& grid = seat_in(context).match->sight();
        return SightSize{static_cast<int32_t>(grid.width), static_cast<int32_t>(grid.height)};
    };
    hooks.keep_contacts = [](void* context) {
        const auto& owner = seat_in(context);
        owner.match->keep_player_contacts(owner.player, true);
    };
    hooks.contacts = [](void* context) -> std::span<const uint8_t> {
        const auto& owner = seat_in(context);
        return owner.match->player_contact_bits(owner.player);
    };
    hooks.contacts_tick = [](void* context, uint32_t* out) {
        const auto& owner = seat_in(context);
        *out = owner.match->player_contacts_tick(owner.player);
        return true;
    };
    hooks.enemy_contact = read_contact;
    hooks.world_slots = [](void* context) { return world_in(context).unit_slot_count; };
    hooks.occupied = [](void* context, uint16_t slot, int player) {
        const auto& unit = world_in(context).units[slot];
        return unit.type_index != 0 && (player < 0 || unit.owner_index == player);
    };
    hooks.unit_standing = match_standing;
    hooks.unit_generation = match_generation;
    hooks.unit_count = match_unit_count;
    hooks.unit_changes = read_unit_changes;
    hooks.count_types = count_own_types;
    hooks.type_category = read_type_category;
    hooks.unit_limit = read_unit_limit;
    hooks.player = match_player;
    return hooks;
}

} // namespace oa::sim::brains
