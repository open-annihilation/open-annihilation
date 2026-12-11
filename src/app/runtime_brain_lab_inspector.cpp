// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Brain Lab unit inspector's reading of the match (brain_lab_inspector.hpp):
// a click on a unit in a Brain Lab match shows it, and each tick's end reads
// it again. The reading copies the unit's record, its order queues (as the
// match view copies them), its navigator's route, its weapon slots, and its
// script's threads and pieces. Nothing here writes the match: no script
// runs, no order is given and no flag changes, so the match plays on as it
// would without the inspector.

#include "oa/app/runtime.hpp"

#include "oa/app/brain_lab_inspector.hpp"
#include "oa/app/match_view.hpp"
#include "oa/core/unit.h"
#include "oa/core/unit_def.h"
#include "oa/core/weapon_def.h"
#include "oa/core/world.h"
#include "oa/data/languages/interface_text.hpp"
#include "oa/formats/cob.hpp"
#include "oa/sim/ground_orders/ground_runtime.hpp"
#include "oa/sim/match_runtime.hpp"
#include "oa/sim/model_runtime/instance.hpp"
#include "oa/sim/script_vm.hpp"
#include "brain_lab_state.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

/// A state flag the inspector names, with its bit.
struct NamedFlag {
    uint32_t bit{};          ///< its bit in the field it is read from
    std::string_view word{}; ///< its word, in English; it passes through interface_text
};

/// The bits of Unit.flags the inspector names, in the order it shows them.
constexpr std::array<NamedFlag, 10> kUnitFlags{{
    {OA_UNIT_FLAG_LIVE, "live"},
    {OA_UNIT_FLAG_DEATH_PENDING, "dying"},
    {OA_UNIT_FLAG_BUILDING, "structure"},
    {OA_UNIT_FLAG_HAS_WEAPONS, "armed"},
    {OA_UNIT_FLAG_AIR_BASE, "air base"},
    {OA_UNIT_FLAG_NOT_SELECTABLE, "not selectable"},
    {OA_UNIT_FLAG_RADAR_CONTACT, "radar contact"},
    {OA_UNIT_FLAG_JAMMED, "jammed"},
    {OA_UNIT_FLAG_CLOAK_RUNNING, "cloak on"},
    {OA_UNIT_FLAG_CLOAK_LOCKED, "cloak locked"},
}};

/// The bits of Unit.state_flags the inspector names.
constexpr std::array<NamedFlag, 2> kStateFlags{{
    {OA_UNIT_STATE_ACTIVE, "active"},
    {OA_UNIT_STATE_CLOAKED, "cloaked"},
}};

/// The bits of Unit.build_flags the inspector names: the ones unit scripts
/// read and write.
constexpr std::array<NamedFlag, 4> kBuildFlags{{
    {OA_UNIT_BUILD_IN_BUILD_STANCE, "build stance"},
    {OA_UNIT_BUILD_BUSY, "busy"},
    {OA_UNIT_BUILD_YARD_OPEN, "yard open"},
    {OA_UNIT_BUILD_BUGGER_OFF, "clearing its yard"},
}};

/// A unit carried by another, such as a transport's passenger.
constexpr std::string_view kCarried = "carried";

/// Copies a fixed character field, stopping at the first NUL.
///
/// @param bytes the field
/// @param capacity its size, counting a NUL when it has one
/// @return the text
std::string field_text(const char* bytes, std::size_t capacity) {
    std::size_t length = 0;
    while (length < capacity && bytes[length] != '\0')
        ++length;
    return std::string(bytes, length);
}

/// Returns how finished a unit is, as a percent from 0 to 100.
///
/// @param remaining 1 unfinished through 0 finished
/// @return the percent
int32_t built_percent(float remaining) {
    if (!std::isfinite(remaining))
        return 0;
    const long rounded = std::lround((1.0 - static_cast<double>(remaining)) * 100.0);
    return static_cast<int32_t>(std::clamp<long>(rounded, 0, 100));
}

/// Appends the words of the flags a field holds.
///
/// @param field the field's value
/// @param named the bits it names
/// @param[in,out] words the words so far
template <std::size_t count>
void add_flags(
    uint32_t field, const std::array<NamedFlag, count>& named, std::vector<std::string>& words
) {
    for (const NamedFlag& flag : named)
        if ((field & flag.bit) != 0)
            words.emplace_back(oa::data::languages::interface_text(flag.word));
}

/// Returns the script whose code holds a place: the one whose first word
/// is the last at or before it.
///
/// @param program the unit's COB program
/// @param place the word a thread is at
/// @return the script's name; `?` when no script starts at or before it
std::string script_at(const oa::formats::cob::CobProgram& program, uint32_t place) {
    const oa::formats::cob::Script* holder = nullptr;
    for (const oa::formats::cob::Script& script : program.scripts)
        if (script.entry_word <= place &&
            (holder == nullptr || script.entry_word > holder->entry_word))
            holder = &script;
    return holder != nullptr ? holder->name : std::string("?");
}

/// Returns what a thread of a script does, or nothing for a stopped one.
///
/// @param context the thread's state
/// @param program the unit's COB program, for the script and the piece names
/// @param[out] thread what the inspector shows of it
/// @return false for a stopped thread
bool read_thread(
    const oa::sim::script_vm::ContextSnapshot& context,
    const oa::formats::cob::CobProgram& program,
    BrainLabThread& thread
) {
    using oa::sim::script_vm::ContextState;
    switch (context.state) {
    case ContextState::stopped:
        return false;
    case ContextState::active:
        thread.state = BrainLabThreadState::running;
        break;
    case ContextState::sleeping:
        thread.state = BrainLabThreadState::sleeping;
        thread.sleep = context.sleep_remaining;
        break;
    case ContextState::waiting_for_turn:
        thread.state = BrainLabThreadState::turning;
        break;
    case ContextState::waiting_for_move:
        thread.state = BrainLabThreadState::moving;
        break;
    case ContextState::waiting_for_child:
        thread.state = BrainLabThreadState::calling;
        break;
    }
    thread.script = script_at(program, context.pc);
    if (thread.state == BrainLabThreadState::turning ||
        thread.state == BrainLabThreadState::moving) {
        thread.piece = context.wait_piece < program.piece_names.size()
                           ? program.piece_names[context.wait_piece]
                           : std::to_string(context.wait_piece);
        thread.axis = static_cast<uint8_t>(context.wait_axis);
    }
    return true;
}

} // namespace

uint16_t Runtime::brain_lab_inspected() const noexcept {
    return brain_lab_running() ? brain_lab_->inspected : uint16_t{0};
}

bool Runtime::brain_lab_marks(uint16_t unit) const noexcept {
    return unit != 0 && unit == brain_lab_inspected();
}

void Runtime::inspect_brain_lab_unit(uint16_t unit) {
    if (!brain_lab_running())
        return;
    BrainLabState& state = *brain_lab_;
    state.inspected = 0;
    state.inspection = BrainLabUnit{};
    state.inspector_skip = 0;
    ++state.inspection_revision;
    const oa::World& world = match_->state();
    if (unit == 0 || world.units == nullptr || unit >= world.unit_slot_count)
        return;
    const oa::Unit& record = world.units[unit];
    if (record.type_index == 0 || (record.flags & OA_UNIT_FLAG_LIVE) == 0)
        return;
    state.inspected = unit;
    read_brain_lab_unit();
}

void Runtime::read_brain_lab_unit() {
    if (!brain_lab_running() || brain_lab_->inspected == 0 || brain_lab_->inspection.gone)
        return;
    BrainLabState& state = *brain_lab_;
    const uint16_t id = state.inspected;
    const oa::World& world = match_->state();
    const oa::Unit& unit = world.units[id];
    // A slot emptied, or taken by a unit of another type, no longer holds
    // the unit: its last reading stays.
    if (unit.type_index == 0 || (unit.flags & OA_UNIT_FLAG_LIVE) == 0 ||
        (state.inspection.type_index != 0 && unit.type_index != state.inspection.type_index)) {
        state.inspection.gone = true;
        state.inspection.gone_tick = world.game.tick;
        ++state.inspection_revision;
        return;
    }
    try {
        BrainLabUnit read;
        read.id = id;
        read.tick = world.game.tick;
        read.type_index = unit.type_index;
        read.owner = unit.owner_index;
        read.health = unit.health;
        read.built = built_percent(unit.build_remaining);
        if (world.unit_defs != nullptr && unit.type_index < world.unit_def_count) {
            const oa::UnitDef& type = world.unit_defs[unit.type_index];
            read.type = field_text(type.unit_name, sizeof type.unit_name);
            read.name = field_text(type.description, sizeof type.description);
            if (read.name.empty())
                read.name = field_text(type.name, sizeof type.name);
            read.max_health = static_cast<int32_t>(type.max_damage);
        }
        read.position = {unit.position.x >> 16, unit.position.y >> 16, unit.position.z >> 16};
        read.heading = unit.heading;
        add_flags(unit.flags, kUnitFlags, read.flags);
        add_flags(unit.state_flags, kStateFlags, read.flags);
        add_flags(unit.build_flags, kBuildFlags, read.flags);
        if (unit.attach_parent != 0)
            read.flags.emplace_back(oa::data::languages::interface_text(kCarried));
        read.move_stance = static_cast<uint8_t>(
            (unit.flags & OA_UNIT_FLAG_MOVE_ORDER_MASK) >> OA_UNIT_FLAG_MOVE_ORDER_SHIFT
        );
        read.fire_stance = static_cast<uint8_t>(
            (unit.flags & OA_UNIT_FLAG_FIRE_ORDER_MASK) >> OA_UNIT_FLAG_FIRE_ORDER_SHIFT
        );

        // The queues, as the match view copies them for the MCP tools.
        const MatchView view = match_view(*this);
        if (view.orders != nullptr)
            std::ignore = view.orders(view.context, id, &read.orders);

        // The route its navigator holds.
        const sim::match_runtime::Match& match = *match_;
        if (const sim::ground_orders::GroundRuntime* mover = match.ground_runtime(id)) {
            read.moves = true;
            const sim::ground_orders::Navigation& navigation = mover->navigation;
            read.searching = navigation.needs_search();
            if (sim::ground_orders::route_present(navigation))
                for (uint32_t point = 0;
                     point < navigation.count && point < sim::ground_orders::navigation_capacity;
                     ++point)
                    read.path.push_back({navigation.points[point][0], navigation.points[point][1]});
        }

        // The weapon slots: each one's weapon, reload and target.
        for (std::size_t slot = 0; slot < read.weapons.size(); ++slot) {
            const oa::UnitWeapon& held = unit.weapons[slot];
            const oa::WeaponDef* weapon = oa::world_weapon_def(&world, held.def);
            if (weapon == nullptr)
                continue;
            BrainLabWeapon& shown = read.weapons[slot];
            shown.name = field_text(weapon->key, sizeof weapon->key);
            if (shown.name.empty())
                shown.name = field_text(weapon->name, sizeof weapon->name);
            shown.reload = held.reload;
            shown.reload_time = weapon->reload_time;
            if (held.target_b == OA_UNIT_TARGET_IS_UNIT) {
                shown.target_unit = static_cast<uint16_t>(held.target_a);
            } else {
                shown.ground = true;
                shown.ground_x = held.target_a;
                shown.ground_z = held.target_b;
            }
            shown.aimed = (held.flags & OA_UNIT_WEAPON_AIMED) != 0;
            shown.stockpile = held.stockpile;
        }

        // The script's running threads and its pieces.
        if (sim::match_runtime::UnitInstance* instance = match_->instance(id)) {
            if (sim::match_runtime::ScriptInstance* script = instance->script()) {
                read.scripted = true;
                const oa::formats::cob::CobProgram& program = script->program();
                const sim::script_vm::Vm& machine = script->vm();
                for (std::size_t context = 0; context < sim::script_vm::context_count; ++context) {
                    BrainLabThread thread;
                    if (read_thread(machine.context(context), program, thread))
                        read.threads.push_back(std::move(thread));
                }
                const sim::model_runtime::Instance& model = instance->model();
                for (std::size_t index = 0; index < program.piece_names.size(); ++index) {
                    const sim::model_runtime::PieceState* piece =
                        model.find_piece(static_cast<uint32_t>(index));
                    if (piece == nullptr)
                        continue;
                    BrainLabPiece shown;
                    shown.name = program.piece_names[index];
                    shown.offset = {
                        piece->translation.x, piece->translation.y, piece->translation.z
                    };
                    // COB's axes turn the yz, the xz and the xy words.
                    shown.turn = {
                        static_cast<uint16_t>(piece->rotation.yz),
                        static_cast<uint16_t>(piece->rotation.xz),
                        static_cast<uint16_t>(piece->rotation.xy)
                    };
                    shown.hidden =
                        (piece->flags &
                         static_cast<uint16_t>(sim::model_runtime::PieceFlag::visible)) == 0;
                    read.pieces.push_back(std::move(shown));
                }
            }
        }
        state.inspection = std::move(read);
        ++state.inspection_revision;
    } catch (const std::exception&) {
        // A reading that cannot be taken keeps the last one; the match goes on.
    }
}

} // namespace oa::app
