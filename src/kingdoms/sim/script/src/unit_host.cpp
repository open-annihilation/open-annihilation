// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/script/unit_host.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/script.hpp"
#include "oa/sim/script_vm/piece.hpp"
#include "oa/sim/unit_script.hpp"

#include <array>

namespace oa::kingdoms::sim::script {
namespace {

namespace vm = oa::sim::script_vm;

/// Requires a service only when a running script requests it.
template <class Service>
Service require(Service service, const char* name) {
    if (!service)
        not_implemented(name);
    return service;
}

/// Returns the caller's inclusive unit pool for carry queries.
std::span<const KingdomsUnit> unit_pool(const map::MapWorld& grid) {
    if (!grid.units || !grid.units_end)
        not_implemented("script unit pool");
    return {grid.units, grid.units_end + 1};
}

/// Clears the per-piece transform marker and any cached picture using this piece.
void invalidate(KingdomsModelObject& object, KingdomsModelPiece& piece) noexcept {
    piece.transform_stamp = 0;
    if (vm::piece_bit(piece.flags, 1))
        object.draw_count = 0;
}

/// Stores the low angle word and requests a transform only on change.
void cob_write_script_short(
    HostModel model, uint32_t index, uint32_t axis, uint32_t value
) noexcept {
    auto& piece = model.pieces[index];
    std::array<int16_t, 3> angles{piece.pitch, piece.heading, piece.bank};
    if (vm::set_piece_angle(angles, axis, value)) {
        piece.pitch = angles[0];
        piece.heading = angles[1];
        piece.bank = angles[2];
        invalidate(model.object, piece);
        model.object.transform_dirty = 1;
    }
}

/// Updates visibility after comparing the complete script operand.
void cob_write_script_bit0(HostModel model, uint32_t index, uint32_t value) noexcept {
    auto& piece = model.pieces[index];
    auto flags = piece.flags;
    if (vm::set_piece_visibility(flags, value)) {
        piece.flags = flags;
        invalidate(model.object, piece);
    }
}

/// Sets the cache bit and forces both layers to refresh.
void cob_set_script_bit1(HostModel model, uint32_t index, uint32_t value) noexcept {
    auto& piece = model.pieces[index];
    piece.flags = vm::with_piece_bit(piece.flags, 1, value);
    model.object.refresh_layers = 1;
    model.object.draw_count = 0;
}

/// Sets the shading bit and clears the cached picture.
void cob_set_script_bit2(HostModel model, uint32_t index, uint32_t value) noexcept {
    auto& piece = model.pieces[index];
    piece.flags = vm::with_piece_bit(piece.flags, 2, value);
    model.object.draw_count = 0;
}

/// Sets or clears the shadow bit and clears the cached picture.
void cob_set_script_bit3(HostModel model, uint32_t index, uint32_t value) noexcept {
    auto& piece = model.pieces[index];
    piece.flags = vm::with_piece_bit(piece.flags, pieces::shadow_bit, value);
    model.object.draw_count = 0;
}

/// Reads the visibility bit alone.
uint32_t cob_script_bit0(const KingdomsModelPiece& piece) noexcept {
    return vm::piece_bit(piece.flags, 0);
}

/// Reads the cache bit alone.
uint32_t cob_script_bit1(const KingdomsModelPiece& piece) noexcept {
    return vm::piece_bit(piece.flags, 1);
}

/// Reads the shading bit alone.
uint32_t cob_script_bit2(const KingdomsModelPiece& piece) noexcept {
    return vm::piece_bit(piece.flags, 2);
}

} // namespace

UnitHost::UnitHost(KingdomsUnit& unit, HostServices services) noexcept
    : unit_(unit), services_(services) {
}

std::optional<HostModel> UnitHost::model(uint32_t piece) const {
    auto result = require(services_.model, "unit model")(services_.context, unit_.script_machine);
    if (piece >= result.pieces.size())
        return std::nullopt;
    return result;
}

values::ValueWorld UnitHost::world() const {
    return require(services_.world, "script world")(services_.context, unit_);
}

vm::MachineHooks UnitHost::hooks() noexcept {
    vm::MachineHooks result{};
    result.context = this;
    result.set_piece_flag = [](void* context, uint32_t piece, int32_t on) {
        static_cast<UnitHost*>(context)->set_shadow(piece, static_cast<uint32_t>(on));
    };
    if (services_.commands.play_sound)
        result.play_sound = [](void* context, uint32_t string, int32_t volume) {
            const auto& ops = static_cast<UnitHost*>(context)->services_.commands;
            return ops.play_sound(ops.context, string, volume);
        };
    if (services_.commands.mission_command)
        result.mission_command =
            [](void* context, uint32_t string, const uint32_t* args, std::size_t count) {
                const auto& ops = static_cast<UnitHost*>(context)->services_.commands;
                return ops.mission_command(ops.context, string, args, count);
            };
    if (services_.commands.piece_and_string)
        result.piece_and_string = [](void* context, uint32_t piece, uint32_t string) {
            const auto& ops = static_cast<UnitHost*>(context)->services_.commands;
            ops.piece_and_string(ops.context, piece, string);
        };
    if (services_.commands.piece_query)
        result.piece_query = [](void* context, uint32_t piece) {
            const auto& ops = static_cast<UnitHost*>(context)->services_.commands;
            return ops.piece_query(ops.context, piece);
        };
    return result;
}

int32_t UnitHost::piece_position(uint32_t piece, uint32_t axis) const {
    const auto live = model(piece);
    return live ? values::cob_read_static_var({live->pieces}, piece, axis) : 0;
}

int32_t UnitHost::piece_angle(uint32_t piece, uint32_t axis) const {
    const auto live = model(piece);
    return live ? values::cob_read_script_short({live->pieces}, piece, axis) : 0;
}

uint32_t UnitHost::piece_visible(uint32_t piece) const {
    const auto live = model(piece);
    return live ? cob_script_bit0(live->pieces[piece]) : 0;
}

uint32_t UnitHost::piece_cached(uint32_t piece) const {
    const auto live = model(piece);
    return live ? cob_script_bit1(live->pieces[piece]) : 0;
}

uint32_t UnitHost::piece_shaded(uint32_t piece) const {
    const auto live = model(piece);
    return live ? cob_script_bit2(live->pieces[piece]) : 0;
}

void UnitHost::set_piece_position(uint32_t piece, uint32_t axis, int32_t value) {
    if (const auto live = model(piece))
        values::cob_write_static_var(live->object, live->pieces, piece, axis, value);
}

void UnitHost::set_piece_angle(uint32_t piece, uint32_t axis, uint32_t value) {
    if (const auto live = model(piece))
        cob_write_script_short(*live, piece, axis, value);
}

void UnitHost::set_piece_visible(uint32_t piece, uint32_t value) {
    if (const auto live = model(piece))
        cob_write_script_bit0(*live, piece, value);
}

void UnitHost::set_piece_cached(uint32_t piece, uint32_t value) {
    if (const auto live = model(piece))
        cob_set_script_bit1(*live, piece, value);
}

void UnitHost::set_piece_shaded(uint32_t piece, uint32_t value) {
    if (const auto live = model(piece))
        cob_set_script_bit2(*live, piece, value);
}

void UnitHost::dont_shadow(uint32_t piece) {
    set_shadow(piece, 0);
}

void UnitHost::set_shadow(uint32_t piece, uint32_t value) {
    if (const auto live = model(piece))
        cob_set_script_bit3(*live, piece, value);
}

void UnitHost::ignored_piece_op(uint32_t, uint32_t, uint32_t) {
}

void UnitHost::emit_sfx(uint32_t piece, int32_t effect) {
    if (model(piece))
        require(services_.emit, "script effect")(services_.context, unit_, piece, effect);
}

void UnitHost::explode(uint32_t piece, int32_t flags) {
    if (model(piece))
        require(services_.explode, "script explosion")(services_.context, unit_, piece, flags);
}

int32_t
UnitHost::get_unit_value(int32_t selector, int32_t first, int32_t second, int32_t, int32_t) {
    auto match = world();
    match.table.pieces =
        require(services_.model, "unit model")(services_.context, unit_.script_machine).pieces;
    return values::cob_query_unit_value(match, unit_, selector, first, second);
}

void UnitHost::set_unit_value(int32_t selector, int32_t value) {
    auto match = world();
    auto live = require(services_.model, "unit model")(services_.context, unit_.script_machine);
    match.table.pieces = live.pieces;
    match.object = &live.object;
    values::cob_set_unit_value(match, unit_, selector, value);
}

void UnitHost::attach_unit(int32_t slot, int32_t piece, int32_t mode) {
    require(services_.attach, "script attach")(services_.context, unit_, slot, piece, mode);
}

void UnitHost::drop_unit(int32_t slot) {
    require(services_.drop, "script drop")(services_.context, unit_, slot);
}

uint32_t UnitHost::is_carrying_unit(uint32_t slot) {
    auto live = require(services_.model, "unit model")(services_.context, unit_.script_machine);
    const auto& grid = world().grid;
    const oa_ref32 begin = require(grid.game, "script match")->unit_array_begin;
    return pieces::cob_chain_has_id(live.object, unit_pool(grid), begin, slot);
}

uint32_t UnitHost::carrier_unit_id() {
    // The carrier link is the carrier's place in the match's unit array.
    struct Carriers {
        std::span<const KingdomsUnit> units;
        oa_ref32 begin;
    };

    const auto& grid = world().grid;
    const Carriers carriers{unit_pool(grid), require(grid.game, "script match")->unit_array_begin};
    return oa::sim::unit_script::unit_script_carrier_id(
        &carriers,
        &unit_,
        [](const Carriers* pool, const KingdomsUnit* unit) -> const KingdomsUnit* {
            const uint32_t index = map::carried_unit_slot(pool->begin, unit->carrier);
            return index && index < pool->units.size() ? &pool->units[index] : nullptr;
        },
        [](const KingdomsUnit* carrier) { return carrier->slot_index; }
    );
}

uint32_t UnitHost::random_bounded(uint32_t bound) {
    auto* state = require(world().grid.random_state, "script generator");
    return oa::base::game_math::random_bounded(*state, bound);
}

} // namespace oa::kingdoms::sim::script
