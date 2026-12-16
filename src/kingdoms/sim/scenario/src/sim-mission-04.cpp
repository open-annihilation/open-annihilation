// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match setup, mission events and the lifetime of the seat lists.
#include "oa/kingdoms/sim/scenario.hpp"

#include "oa/sim/particle_steps.hpp"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <utility>

namespace oa::kingdoms::sim::scenario::mission_state {
namespace {

/// Stops on an unbound service the current operation needs.
template <typename Function>
Function require(Function function, const char* name) {
    if (!function)
        not_implemented(name);
    return function;
}

/// Returns one reservation to the owner's free stack.
void release(FreeBlocks& free, oa_ref32 block) {
    if (!block)
        return;
    if (free.count >= free.slots.size())
        not_implemented("mission free blocks");
    free.slots[free.count++] = block;
}

/// Removes the first reference. The final slot retains its old value.
void remove_at(RefRange& range, std::span<oa_ref32> items, size_t index) {
    constexpr uint32_t item_bytes = sizeof(oa_ref32);
    const uint32_t bytes = range.end - range.begin;
    if (bytes > items.size_bytes() || bytes % item_bytes != 0)
        not_implemented("mission reference list");
    const auto used = items.first(bytes / item_bytes);
    auto tail = used.subspan(index);
    std::move(tail.begin() + 1, tail.end(), tail.begin());
    range.end -= item_bytes;
}

/// Resolves the information block of a player in the selected match.
KingdomsPlayerInfo& info(const MatchHooks& hooks, const KingdomsPlayer& player) {
    return require(hooks.player_info, "player info")(hooks.context, player.player_info);
}

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    static constexpr std::string_view pending[] = {"campaign_load_session_state"};
    return pending;
}

void sim_command_kill_side(
    combat::Announcements& match,
    const ai::profile::ProfileTokens& tokens,
    const CommandHooks& hooks
) {
    constexpr int32_t command_only = 1;
    constexpr int32_t player_word = 1;
    constexpr int32_t default_player = 0;
    if (tokens.count == command_only) {
        core::pool::sim_kill_every_live_unit(match.units, match.death);
    } else {
        const int32_t player = require(hooks.token_int, "console_get_token_int")(
            hooks.context, tokens, player_word, default_player
        );
        combat::sim_destroy_player_units(match, static_cast<uint32_t>(player));
    }
    require(hooks.disable_end, "sim_disable_mission_end")(
        hooks.context, match.units.game->mission_end
    );
}

void sim_open_match_kind(
    KingdomsGame& game,
    ai::knowledge::AiNameList& lobby,
    int32_t kind,
    std::span<uint32_t, OA_KINGDOMS_PLAYER_RECORD_COUNT> roster,
    ai::knowledge::AiNameStore names,
    uint32_t& seed,
    const MatchHooks& hooks
) {
    constexpr int32_t campaign = 1;
    constexpr int32_t skirmish = 2;
    constexpr int32_t multiplayer = 3;
    constexpr uint8_t no_colour = 255;
    constexpr uint8_t keep_setup = 0xdf;
    constexpr uint32_t network_delay = 150;
    require(hooks.select_kind, "mission_open_kind")(hooks.context, kind);
    static_assert(sizeof(LobbyFields) == sizeof lobby.lobby_fields);
    LobbyFields controls{};
    std::memcpy(&controls, lobby.lobby_fields, sizeof controls);
    controls.active = 0;
    std::memcpy(lobby.lobby_fields, &controls, sizeof controls);
    const auto seats = std::span(game.players).first<OA_KINGDOMS_PLAYER_COUNT>();
    for (const auto& player : seats)
        info(hooks, player).colour = no_colour;
    for (const auto& player : seats) {
        auto& record = info(hooks, player);
        static_assert(sizeof record.block_after_unit_modulus_low == sizeof(uint8_t));
        uint8_t flags{};
        std::memcpy(
            &flags, record.block_after_unit_modulus_low, sizeof record.block_after_unit_modulus_low
        );
        flags &= keep_setup;
        std::memcpy(
            record.block_after_unit_modulus_low, &flags, sizeof record.block_after_unit_modulus_low
        );
    }
    ai::knowledge::sim_load_ai_names(lobby, names, seed, hooks.names);
    if (kind == campaign || kind == skirmish) {
        if (kind == campaign)
            require(hooks.campaign, "open campaign")(hooks.context, game.mission, "");
        else
            map::open_first_listed_map(hooks.maps);
        require(hooks.reset_roster, "net_reset_player_roster")(hooks.context);
        game.player_count = 0;
    } else if (kind == multiplayer) {
        std::memcpy(&controls, lobby.lobby_fields, sizeof controls);
        controls.delay = network_delay;
        std::memcpy(lobby.lobby_fields, &controls, sizeof controls);
        if (game.local_seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
            not_implemented("local seat");
        auto& local = game.players[game.local_seat];
        require(hooks.player_colour, "net_forward_player_colour")(
            hooks.context, local, info(hooks, local).colour
        );
        std::ranges::fill(roster, 0);
        require(hooks.send_setup, "net_send_player_setup")(hooks.context);
    }
}

void sim_release_mission_blocks(
    KingdomsGame& game, Mission& mission, FreeBlocks& free, const MissionHooks& hooks
) {
    const oa_ref32 end = game.mission_end;
    if (end) {
        require(hooks.free_end_lists, "sim_free_end_lists")(hooks.context, end);
        release(free, end);
        game.mission_end = 0;
    }
    require(hooks.clear_placements, "clear mission placements")(hooks.context, mission);
    release(free, mission.features);
    release(free, mission.rules);
    release(free, mission.units);
    if (mission.archive)
        require(hooks.unmount, "vfs_unmount_hapifile")(hooks.context, mission.archive);
    require(hooks.close_tree, "close campaign tree")(hooks.context, mission.tree);
}

void sim_free_mission(
    KingdomsGame& game, Mission& mission, FreeBlocks& free, const MissionHooks& hooks
) {
    const oa_ref32 active = game.mission;
    if (active) {
        sim_release_mission_blocks(game, mission, free, hooks);
        release(free, active);
    }
    game.mission = 0;
}

void sim_forward_unit_created(
    map_script::MapScriptHolder& holder, KingdomsUnit& unit, const map_script::MapScriptHooks& hooks
) {
    map_script::sim_script_unit_created(holder.script, unit, hooks);
}

void sim_free_stack_blocks(StackAlloc& stack, std::span<oa_ref32> entries, FreeBlocks& free) {
    release(free, stack.index);
    while (stack.blocks.begin != stack.blocks.end) {
        if (entries.empty())
            not_implemented("stack blocks");
        release(free, entries.front());
        remove_at(stack.blocks, entries, 0);
    }
}

void sim_teardown_stack_alloc(
    StackAlloc& stack, oa_ref32 methods, std::span<oa_ref32> entries, FreeBlocks& free
) {
    stack.methods = methods;
    sim_free_stack_blocks(stack, entries, free);
    release(free, stack.blocks.begin);
    stack.blocks = {};
}

oa_ref32 sim_clear_seat_slots(SeatSlots& table, oa_ref32 reference) noexcept {
    constexpr uint32_t tag_shift = 24;
    for (auto& seat : table.seats) {
        seat.tag = static_cast<uint8_t>(reference >> tag_shift);
        seat.objects = {};
    }
    return reference;
}

void sim_release_seat_slots(SeatStore& store, FreeBlocks& free, const SeatHooks& hooks) {
    constexpr uint32_t release_object = 1;
    for (size_t i = 0; i < std::size(store.table.seats); ++i) {
        auto& range = store.table.seats[i].objects;
        const auto entries = store.objects[i];
        while (range.begin != range.end) {
            if (entries.empty())
                not_implemented("seat objects");
            const oa_ref32 object = entries.front();
            if (object)
                require(hooks.destroy, "destroy seat object")(
                    hooks.context, object, release_object
                );
            remove_at(range, entries, 0);
        }
    }
    for (auto it = std::rbegin(store.table.seats); it != std::rend(store.table.seats); ++it) {
        release(free, it->objects.begin);
        it->objects = {};
    }
}

void sim_alloc_seat_objects(KingdomsGame& game, SeatStore& store) noexcept {
    const oa_ref32 table = std::exchange(store.available, 0u);
    game.seat_objects = table ? sim_clear_seat_slots(store.table, table) : 0;
}

void sim_free_seat_objects(
    KingdomsGame& game, SeatStore& store, FreeBlocks& free, const SeatHooks& hooks
) {
    const oa_ref32 table = game.seat_objects;
    if (table) {
        sim_release_seat_slots(store, free, hooks);
        store.available = table;
        game.seat_objects = 0;
    }
}

void render_forward_effect_prune(
    const KingdomsGame& game, SeatStore& store, const EffectSteps& hooks
) {
    if (!game.seat_objects)
        not_implemented("effect manager");
    auto& life = hooks.lifetime;
    for (size_t i = 0; i < std::size(store.table.seats); ++i) {
        auto& range = store.table.seats[i].objects;
        const auto entries = store.objects[i];
        oa::sim::effect_particles::steps::tick_layer(
            [&](uint32_t index) {
                const auto bytes = range.end - range.begin;
                if (bytes > entries.size_bytes() || bytes % sizeof(oa_ref32))
                    not_implemented("effect range");
                return index < bytes / sizeof(oa_ref32);
            },
            [&](uint32_t index) { return entries[index]; },
            [&](oa_ref32 object) {
                return require(hooks.expired, "effect expired")(life.context, object) != 0;
            },
            [&](uint32_t index, oa_ref32 object) {
                if (object)
                    require(life.destroy, "destroy seat object")(life.context, object, 1);
                remove_at(range, entries, index);
                return index;
            },
            [&](uint32_t, oa_ref32 object) {
                require(hooks.advance, "effect tick")(life.context, object);
            }
        );
    }
}

} // namespace oa::kingdoms::sim::scenario::mission_state
