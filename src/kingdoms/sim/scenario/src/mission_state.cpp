// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match setup, mission events and the lifetime of the seat lists.
#include "oa/kingdoms/sim/scenario.hpp"

#include "oa/sim/particle_steps.hpp"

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

} // namespace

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

void sim_forward_unit_created(
    map_script::MapScriptHolder& holder, KingdomsUnit& unit, const map_script::MapScriptHooks& hooks
) {
    map_script::sim_script_unit_created(holder.script, unit, hooks);
}

oa_ref32 sim_clear_seat_slots(SeatSlots& table, oa_ref32 reference) noexcept {
    constexpr uint32_t tag_shift = 24;
    for (auto& seat : table.seats) {
        seat.tag = static_cast<uint8_t>(reference >> tag_shift);
        seat.objects = {};
    }
    return reference;
}

void sim_alloc_seat_objects(KingdomsGame& game, SeatStore& store) noexcept {
    const oa_ref32 table = std::exchange(store.available, 0u);
    game.seat_objects = table ? sim_clear_seat_slots(store.table, table) : 0;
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
