// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "saved_units.hpp"
#include "oa/app/shell/script_save.hpp"
#include "oa/data/saves/save_mutators.hpp"
#include "oa/formats/cob.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/sim/script/machine.hpp"
#include "oa/kingdoms/sim/script/program.hpp"
#include "oa/sim/script_state.hpp"
#include "oa/kingdoms/sim/combat/hits.hpp"

#include <bit>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace oa::kingdoms::app {
namespace {
namespace sb = oa::data::save_bank;
namespace persist = data::persist;
namespace orders = sim::orders;
namespace squads = sim::ai::squads;
using oa::base::bytes::load_le16;
using oa::base::bytes::load_le32;
using persist::SavedUnit;

template <class Call>
Call require(Call call, const char* name) {
    if (!call)
        persist::not_implemented(name);
    return call;
}

/// Placement owns the two low bits. The saved groups exclude the live bit.
void restore_flags(KingdomsUnit& unit, uint32_t flags, uint32_t extra) {
    constexpr uint32_t nibble = 0xf;
    constexpr uint32_t low = 0x3fc;
    constexpr uint32_t middle = 0x800;
    constexpr uint32_t high = 0x3ff000;
    constexpr uint32_t top = 0xf0000000;
    unit.script_bits = static_cast<uint8_t>((unit.script_bits & ~nibble) | (flags & nibble));
    unit.flags = (unit.flags & ~(low | middle | high | top)) | ((flags >> 4) & low) |
                 ((flags >> 3) & middle) | ((flags >> 6) & high) | (extra << 28);
    unit.flag_tail = (unit.flag_tail & ~nibble) | ((extra >> 5) & nibble);
}

void restore_tracks(KingdomsUnit& unit, const SavedUnit& saved) {
    constexpr auto limit = static_cast<int>(std::extent_v<decltype(KingdomsUnit::track_unit)>);
    const int count = saved.track_count;
    unit.track_count = count < -1 || count > limit ? 0 : saved.track_count;
    for (int i = 0; i < limit; ++i)
        unit.track_unit[i] = i < unit.track_count ? load_le16(saved.track_unit[i]) : 0;
    unit.saved_cell_x = load_le16(saved.saved_cell_x);
    unit.saved_cell_z = load_le16(saved.saved_cell_z);
    unit.stage = saved.stage;
}

void restore_slots(KingdomsUnit& unit, const SavedUnit& saved) {
    constexpr uint16_t saved_bits = 7;
    for (size_t i = 0; i < std::size(saved.weapons); ++i) {
        const auto& source = saved.weapons[i];
        auto& slot = unit.weapons[i];
        auto target = sim::combat::read_target(slot);
        target.unit_or_x = static_cast<int16_t>(load_le16(source.reload_state));
        target.marker_or_z = load_le16(source.reload_state + sizeof target.unit_or_x);
        std::memcpy(slot.block_after_weapon, &target, sizeof target);
        slot.switch_reload = load_le16(source.switch_reload);
        slot.aim_a = load_le16(source.aim_a);
        slot.aim_b = load_le16(source.aim_b);
        slot.flags =
            static_cast<uint16_t>((slot.flags & ~saved_bits) | (source.flags & saved_bits));
    }
}

/// Both queues share the numbering in the bank. Keep their tails separate
/// so that interleaved records retain the order in which they were saved.
void restore_orders(KingdomsUnit& unit, int32_t count, sb::Bank& bank, orders::OrderQueueEnv& env) {
    constexpr uint32_t secondary = 0x20000;
    orders::KingdomsOrder* ordinary_tail{};
    orders::KingdomsOrder* secondary_tail{};
    for (int32_t i = 0; i < count; ++i) {
        char name[32]{};
        std::snprintf(
            name,
            sizeof name,
            "u%04xm%04x",
            static_cast<unsigned>(unit.slot_index),
            static_cast<unsigned>(i)
        );
        auto& node = orders::order_store_take(env);
        orders::sim_parse_build_script(node, &unit, &bank, name, env);
        if (!node.kind) {
            orders::order_destroy(node, env);
            orders::order_store_release(env, node);
            continue;
        }
        const bool flagged = (node.marks & secondary) != 0;
        auto*& tail = flagged ? secondary_tail : ordinary_tail;
        if (tail)
            tail->next = node.self;
        else if (flagged)
            unit.flagged_node_list = node.self;
        else
            unit.node_list = node.self;
        tail = &node;
    }
    if (unit.node_list)
        orders::sim_notify_bound_object(env.orders->orders[unit.node_list], env);
}

void restore_squad(UnitSession& match, KingdomsUnit& unit, const SavedUnit& saved) {
    constexpr uint32_t marked = 0x10;
    auto& calls = match.pool.calls;
    require(calls.assign_squad, "sim_assign_unit_squad")(
        calls.context, unit, static_cast<int32_t>(load_le32(saved.squad_index))
    );
    const auto seat = unit.seat_byte;
    if (seat >= match.squads.size() || seat >= OA_KINGDOMS_PLAYER_COUNT)
        throw std::runtime_error("saved unit has no squad table");
    auto& table = match.squads[seat];
    const auto* player = &match.pool.game->players[seat];
    const auto index = static_cast<int32_t>(unit.squad_index);
    if (load_le32(saved.extra_flags) & marked)
        squads::sim_set_squad_mark(player, index, 1, table);
    for (int32_t i = 0; i < static_cast<int32_t>(std::size(saved.squad_values)); ++i)
        squads::sim_set_squad_dword(
            player, index, i, static_cast<int32_t>(load_le32(saved.squad_values[i])), table
        );
}

KingdomsUnit*
restore_unit(UnitSession& match, const SavedUnit& saved, int32_t index, sb::Bank& bank) {
    auto& pool = match.pool;
    auto& calls = pool.calls;
    char name[sizeof saved.unitname + 1]{};
    std::memcpy(name, saved.unitname, sizeof saved.unitname);
    const uint16_t type = require(match.type, "find_unit_type_id")(calls.context, name);
    const uint16_t slot = load_le16(saved.slot);
    const uint32_t flags = load_le32(saved.flags);
    constexpr uint32_t placement_mask = 3;
    const uint32_t mode = (flags >> 4) & placement_mask;
    auto* placed = require(match.place, "sim_place_unit")(
        pool,
        saved.seat,
        type,
        static_cast<int32_t>(load_le32(saved.pos_x)),
        static_cast<int32_t>(load_le32(saved.pos_y)),
        static_cast<int32_t>(load_le32(saved.pos_z)),
        1,
        mode,
        slot,
        0,
        0
    );
    if (!placed)
        return nullptr;
    auto& unit = *placed;
    unit.bank = load_le16(saved.bank);
    unit.heading = load_le16(saved.heading);
    unit.pitch = load_le16(saved.pitch);
    unit.health = static_cast<int16_t>(load_le16(saved.health));
    unit.kill_count = load_le16(saved.kill_count);
    unit.experience = static_cast<int32_t>(load_le32(saved.experience));
    unit.level_override = std::bit_cast<float>(load_le32(saved.level_override));
    unit.pos_y = static_cast<int32_t>(load_le32(saved.pos_y));
    if (auto* carrier = sim_eval_unit_expr(match, load_le16(saved.carrier), bank)) {
        const auto ref = pool.game->unit_array_begin + carrier->slot_index * sizeof(KingdomsUnit);
        require(calls.send_carry_link, "send_carry_link")(
            calls.context,
            unit,
            static_cast<int32_t>(ref),
            saved.attach_piece,
            static_cast<int32_t>(mode),
            1
        );
    }
    const auto* credit = sim_eval_unit_expr(match, load_le16(saved.credit_unit), bank);
    unit.credit_unit = credit ? credit->slot_index + 1u : 0;
    unit.attach_piece = saved.attach_piece;
    unit.credit_seat = saved.credit_seat;
    unit.cell[0] = static_cast<int16_t>(load_le16(saved.cell_x));
    unit.cell[1] = static_cast<int16_t>(load_le16(saved.cell_z));
    unit.footprint_x = static_cast<int16_t>(load_le16(saved.footprint_x));
    unit.footprint_z = static_cast<int16_t>(load_le16(saved.footprint_z));
    unit.build_remaining = std::bit_cast<float>(load_le32(saved.build_remaining));
    unit.credit_state = saved.credit_state;
    unit.place_mark_a = saved.place_mark_a;
    unit.place_mark_b = saved.place_mark_b;
    unit.dirty_bits = load_le32(saved.dirty_bits);
    unit.attach_extra = saved.attach_extra;
    unit.activity = static_cast<uint8_t>(load_le16(saved.activity));
    unit.callback_cleared = load_le32(saved.callback_cleared);
    restore_flags(unit, flags, load_le32(saved.extra_flags));
    unit.activity_gate = saved.activity_gate;
    unit.step_code = saved.step_code;
    unit.trigger_bits = load_le32(saved.trigger_bits);
    unit.speed_limit = static_cast<int32_t>(load_le32(saved.speed_limit));
    unit.attack_scale = std::bit_cast<float>(load_le32(saved.attack_scale));
    unit.armor_scale = std::bit_cast<float>(load_le32(saved.armor_scale));
    restore_tracks(unit, saved);
    persist::save_read_unit_acc(bank, unit);
    if (load_le32(saved.has_motion)) {
        if (!pool.motion.blocks || !unit.motion ||
            unit.motion > static_cast<uint32_t>(pool.motion.capacity))
            throw std::runtime_error("saved unit has no motion record");
        persist::save_read_unit_mobility(bank, unit, pool.motion.blocks[unit.motion - 1]);
    }
    restore_squad(match, unit, saved);
    restore_orders(unit, static_cast<int32_t>(load_le32(saved.order_count)), bank, match.queue);
    char script[32]{};
    std::snprintf(script, sizeof script, "Script%i", index);
    sb::bank_open_blob_name(&bank, script);
    require(match.script, "sim_load_piece_states")(match, unit, bank);
    restore_slots(unit, saved);
    constexpr uint8_t refresh = 4;
    if (unit.script_bits & refresh)
        require(match.refresh, "map_refresh_footprint")(unit, pool.map, pool.footprint);
    return placed;
}
} // namespace

KingdomsUnit* sim_eval_unit_expr(UnitSession& match, uint16_t slot, sb::Bank& bank) {
    auto& pool = match.pool;
    const auto& game = *pool.game;
    if (!slot || slot >= pool.unit_count || game.unit_array_end < game.unit_array_begin ||
        slot > (game.unit_array_end - game.unit_array_begin) / sizeof(KingdomsUnit))
        return nullptr;
    auto& live = pool.units[slot];
    if (live.flags & OA_KINGDOMS_UNIT_ALIVE)
        return &live;
    const int32_t count = sb::bank_get_int(&bank, "Number of Units", 0);
    for (int32_t index = 0; index < count; ++index) {
        if (!sb::bank_open_blob_id(&bank, index))
            return nullptr;
        sb::bank_blob_seek(&bank, 0);
        SavedUnit saved{};
        if (sb::bank_blob_read(&bank, &saved, sizeof saved) != sizeof saved)
            return nullptr;
        if (load_le16(saved.slot) == slot)
            return restore_unit(match, saved, index, bank);
    }
    return nullptr;
}

namespace {
UnitSession& session(void* owner) {
    return *static_cast<UnitSession*>(owner);
}

const KingdomsUnitDef& unit_definition(void* owner, oa_ref32 ref) {
    const auto& pool = session(owner).pool;
    if (!ref || ref >= static_cast<uint32_t>(pool.def_count))
        throw std::runtime_error("missing saved unit definition");
    return pool.defs[ref];
}

/// The script machine belongs to the slot, while the program belongs to its type.
struct UnitProgram {
    oa::sim::script_vm::Vm& machine;
    const oa::formats::cob::CobProgram& image;
};

UnitProgram unit_program(UnitSession& match, oa_ref32 script) {
    const auto& pool = match.pool;
    auto& scripts = match.scripts;
    if (!script || script > scripts.slots.size() || script > static_cast<uint32_t>(pool.unit_count))
        throw std::runtime_error("missing saved unit script");
    const auto& unit = pool.units[script - 1];
    const auto image = unit_definition(&match, unit.def).script;
    auto& slot = scripts.slots[script - 1];
    if (!slot.owner || !image || image > scripts.images.size())
        throw std::runtime_error("missing saved unit program");
    return {slot.owner->machine, scripts.images[image - 1]};
}

void write_unit_script(void* owner, oa_ref32 script, sb::Bank& bank) {
    if (!script)
        return;
    const auto program = unit_program(session(owner), script);
    if (!oa::app::shell::write_script_state(
            bank, program.machine, program.image, {sim::script::machine::thread_count}
        ))
        throw std::runtime_error("could not save the unit script");
}

const squads::SquadTable& squad_table(const UnitSession& match, oa_ref32 seat) {
    if (!seat || seat > match.squads.size() || seat > OA_KINGDOMS_PLAYER_COUNT)
        throw std::runtime_error("missing saved squad owner");
    return match.squads[seat - 1];
}
} // namespace

void read_unit_script(UnitSession& match, KingdomsUnit& unit, sb::Bank& bank) {
    if (!unit.script && !sb::bank_blob_size(&bank))
        return;
    const auto program = unit_program(match, unit.script);
    if (!oa::app::shell::read_script_state(
            bank, program.machine, program.image, {sim::script::machine::thread_count}
        ))
        throw std::runtime_error("could not restore the unit script");
}

namespace {
/// An installed script and a machine that runs it for no unit.
struct InstalledScript {
    oa::formats::cob::CobProgram image;
    oa::sim::script_vm::Vm machine;
};

std::optional<InstalledScript>
installed_script(const AssetStore& store, const std::string& unit_name) {
    const auto file = store.read_if_present("scripts/" + unit_name + ".cob");
    if (!file)
        return std::nullopt;
    auto loaded = sim::script::program::cob_load_script_blob(file->bytes);
    if (!loaded.ok())
        return std::nullopt;
    auto& image = *loaded.value;
    oa::sim::script_vm::Vm machine(
        oa::sim::script_vm::Program{
            image.code,
            image.entry_points,
            image.header.static_variable_count,
            image.header.piece_count
        },
        sim::script::machine::profile(1, {})
    );
    return InstalledScript{std::move(image), std::move(machine)};
}
} // namespace

bool saved_scripts_fit(sb::Bank& bank, const AssetStore& store) {
    const auto mutators = oa::data::saves::save_read_mutators(&bank);
    if (store.mutator_layer_mounted() || (mutators && !mutators->empty()))
        return true;
    if (!sb::bank_open_account(&bank, "Units"))
        return true;
    std::map<std::string, std::optional<InstalledScript>> scripts;
    const int32_t count = sb::bank_get_int(&bank, "Number of Units", 0);
    for (int32_t index = 0; index < count; ++index) {
        SavedUnit saved{};
        // An older, shorter record is not restored.
        if (!sb::bank_open_blob_id(&bank, index) ||
            sb::bank_blob_read(&bank, &saved, sizeof saved) != sizeof saved)
            continue;
        char name[sizeof saved.unitname + 1]{};
        std::memcpy(name, saved.unitname, sizeof saved.unitname);
        auto entry = scripts.find(name);
        if (entry == scripts.end())
            entry = scripts.emplace(name, installed_script(store, name)).first;
        if (!entry->second)
            continue;
        char record[32]{};
        std::snprintf(record, sizeof record, "Script%i", index);
        sb::bank_open_blob_name(&bank, record);
        if (!oa::app::shell::saved_script_fits(
                bank,
                entry->second->machine,
                entry->second->image,
                {sim::script::machine::thread_count}
            ))
            return false;
    }
    return true;
}

persist::UnitSaveHooks unit_save_hooks(UnitSession& match) {
    persist::UnitSaveHooks hooks{};
    hooks.context = &match;
    hooks.restore = [](void* owner, uint16_t slot, sb::Bank& bank) {
        return sim_eval_unit_expr(session(owner), slot, bank);
    };
    hooks.write_script = write_unit_script;
    hooks.write_order =
        [](void* owner, oa_ref32 ref, const KingdomsUnit& actor, sb::Bank& bank, const char* name) {
            auto& queue = session(owner).queue;
            const auto* store = queue.orders;
            if (!store || !ref || ref >= store->capacity || !store->in_use[ref])
                throw std::runtime_error("missing saved order");
            auto& node = store->orders[ref];
            (void)orders::sim_lookup_build_script(node, actor, &bank, name, queue);
            return node.next;
        };
    hooks.write_mobility = [](void* owner, sb::Bank& bank, const KingdomsUnit& actor) {
        const auto& motions = session(owner).pool.motion;
        if (!motions.blocks || !actor.motion ||
            actor.motion > static_cast<uint32_t>(motions.capacity))
            throw std::runtime_error("missing saved unit motion");
        persist::save_write_unit_mobility(bank, actor, motions.blocks[actor.motion - 1]);
    };
    hooks.definition = unit_definition;
    hooks.linked_unit =
        [](void* owner, oa_ref32 ref, persist::SavedLink link) -> const KingdomsUnit& {
        const auto& pool = session(owner).pool;
        const auto count = static_cast<uint32_t>(pool.unit_count);
        if (link == persist::SavedLink::carrier)
            return orders::seat_selection::unit_at(*pool.game, {pool.units, count}, ref);
        if (!ref || ref > count)
            throw std::runtime_error("missing credited unit");
        return pool.units[ref - 1];
    };
    hooks.squad_value = [](void* owner, oa_ref32 seat, int32_t squad, int32_t slot) {
        const auto& state = session(owner);
        const auto& table = squad_table(state, seat);
        return squads::sim_squad_dword(&state.pool.game->players[seat - 1], squad, slot, table);
    };
    hooks.formation = [](void* owner, oa_ref32 seat, int32_t squad) {
        const auto& state = session(owner);
        const auto& table = squad_table(state, seat);
        return squads::sim_squad_field(&state.pool.game->players[seat - 1], squad, table);
    };
    hooks.model = [](void* owner, oa_ref32 ref) -> const KingdomsModelObject& {
        return sim::script::model_object(session(owner).scripts, ref);
    };
    hooks.reload_state = [](void*, const KingdomsWeaponSlot& slot) {
        const auto target = sim::combat::read_target(slot);
        return static_cast<uint16_t>(target.unit_or_x) |
               (static_cast<uint32_t>(target.marker_or_z) << 16);
    };
    return hooks;
}

} // namespace oa::kingdoms::app
