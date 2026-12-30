// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/match_runtime/unit.hpp"
#include "oa/sim/match_runtime/unit_script_values.hpp"
#include "oa/sim/piece_query.hpp"
#include "oa/sim/unit_script.hpp"
#include <algorithm>
#include <bit>
#include <cstdint>

namespace oa::sim::match_runtime {
UnitHost::UnitHost(
    sim::model_runtime::Instance& instance,
    sim::unit_spawn::Slot& slot,
    std::span<sim::unit_spawn::Slot> pool,
    oa::World& state,
    UnitValueHost& values,
    Effects& effects,
    SharedRandom& random
)
    : ModelHost(instance), slot_(slot), pool_(pool), state_(state), values_(values),
      effects_(effects), random_(random) {
}

void UnitHost::emit_sfx(uint32_t piece, int32_t effect) {
    effects_.emit_sfx(slot_, piece, effect);
}

void UnitHost::explode(uint32_t piece, int32_t flags) {
    effects_.explode_piece(slot_, piece, flags);
}

int32_t
UnitHost::get_unit_value(int32_t selector, int32_t second, int32_t third, int32_t, int32_t) {
    return sim::match_runtime::get_unit_value(
        state_, slot_, pool_, selector, second, third, values_
    );
}

void UnitHost::set_unit_value(int32_t selector, int32_t value) {
    sim::match_runtime::set_unit_value(slot_, selector, value, values_);
}

void UnitHost::attach_unit(int32_t first, int32_t second, int32_t third) {
    effects_.attach_unit(slot_, first, second, third);
}

void UnitHost::drop_unit(int32_t target) {
    effects_.drop_unit(slot_, target);
}

void UnitHost::ignored_piece_op(uint32_t, uint32_t, uint32_t) {
    // The game's unit script host ignores this piece operation.
}

void UnitHost::dont_shadow(uint32_t) {
    // The game's unit script host ignores DONT-SHADOW.
}

uint32_t UnitHost::is_carrying_unit(uint32_t value) {
    return ta_is_carrying(&state_, &slot_.record, value);
}

uint32_t UnitHost::carrier_unit_id() {
    return ta_carrier_id(&state_, &slot_.record);
}

uint32_t UnitHost::random_bounded(uint32_t bound) {
    return random_.bounded(bound);
}

namespace {
sim::model_runtime::Instance
construct_model(const sim::unit_spawn::LoadedType& loaded, sim::unit_spawn::Slot& slot) {
    std::vector<std::string_view> names;
    if (loaded.script)
        for (const auto& name : loaded.script->piece_names)
            names.push_back(name);
    return sim::model_runtime::make_instance(
        loaded.model, reinterpret_cast<uintptr_t>(slot.unit), names
    );
}
} // namespace

UnitInstance::UnitInstance(
    const sim::unit_spawn::LoadedType& loaded,
    sim::unit_spawn::Slot& slot,
    std::span<sim::unit_spawn::Slot> pool,
    oa::World& state,
    UnitValueHost& values,
    Effects& effects,
    SharedRandom& random,
    int32_t scale,
    const SharedScriptProgram* type_script,
    MatchFault* fault,
    ScriptFaultLog* script_faults
)
    : slot_(slot), world_(state), model_(construct_model(loaded, slot)),
      host_(model_, slot, pool, state, values, effects, random), fault_(fault) {
    if (!slot.unit) {
        note("unit instance bound to null unit");
        return;
    }
    if (slot.unit_index >= state.unit_slot_count || state.unit_slot_count != pool.size()) {
        note("unit host attachment table does not match pool");
        return;
    }
    if (const auto* refused = oa::formats::objects3d::model_hierarchy_error(loaded.model.get()))
        note("unit model refused", refused);
    if (loaded.script) {
        if (type_script == nullptr)
            note("unit type has no prepared script program");
        else {
            script_ = std::make_unique<ScriptInstance>(
                loaded.script, *type_script, host_, scale, fault, script_faults, loaded.unit_name
            );
            // Engine callers reach this interpreter through the World's script table.
            oa::sim::unit_script::unit_script_attach(
                &world_,
                &slot_.record,
                &script_->vm(),
                *loaded.script,
                oa::sim::script_vm::find_script
            );
        }
    }
}

UnitInstance::~UnitInstance() {
    if (script_)
        oa::sim::unit_script::unit_script_detach(&world_, &slot_.record, &script_->vm());
}

void UnitInstance::note(std::string_view what, std::string_view detail) noexcept {
    if (fault_)
        fault_->note(what, detail);
}

bool UnitInstance::create() {
    return script_ && script_->call_no_arguments(ScriptFunction::create, true);
}

uint32_t UnitInstance::query_weapon_piece(uint8_t slot) {
    constexpr std::array names{
        ScriptFunction::query_primary,
        ScriptFunction::query_secondary,
        ScriptFunction::query_tertiary
    };
    if (slot >= names.size())
        note("weapon query slot outside 0..2");
    else if (!script_)
        note("weapon query requires COB instance");
    return piece_query::weapon_piece(
        script_ != nullptr && slot < names.size(),
        slot,
        static_cast<uint8_t>(names.size()),
        no_piece,
        [&](uint8_t asked, std::array<int32_t, 4>& args) { script_->query(names[asked], args); }
    );
}

std::array<uint32_t, 3> UnitInstance::query_weapon_world(uint8_t slot) {
    return piece_world(query_weapon_piece(slot));
}

std::array<uint32_t, 3> UnitInstance::query_nano_world() {
    if (!script_ || !slot_.unit)
        return slot_.unit ? slot_.unit->position : std::array<uint32_t, 3>{};
    return piece_query::placed_piece(
        true,
        0,
        [&](std::array<int32_t, 4>& args) {
            script_->query(ScriptFunction::query_nano_piece, args);
        },
        [&](uint32_t piece) { return piece_world(piece); }
    );
}

std::array<uint32_t, 3> UnitInstance::sweet_spot_world() {
    return piece_query::placed_piece(
        script_ != nullptr,
        0,
        [&](std::array<int32_t, 4>& args) { script_->query(ScriptFunction::sweet_spot, args); },
        [&](uint32_t piece) { return piece_box_center(piece); }
    );
}

std::array<uint32_t, 3> UnitInstance::aim_from_world(uint8_t slot) {
    constexpr std::array names{
        ScriptFunction::aim_from_primary,
        ScriptFunction::aim_from_secondary,
        ScriptFunction::aim_from_tertiary
    };
    if (slot >= names.size())
        note("weapon aim slot outside 0..2");
    else if (!script_)
        note("weapon aim requires COB instance");
    return piece_query::aim_from_world(
        script_ != nullptr && slot < names.size(),
        slot,
        static_cast<uint8_t>(names.size()),
        -1,
        no_piece,
        [&](uint8_t asked, std::array<int32_t, 4>& args) { script_->query(names[asked], args); },
        [&](uint8_t asked) { return query_weapon_piece(asked); },
        [&](uint32_t piece) { return piece_world(piece); }
    );
}

void UnitInstance::set_max_reload_time(int32_t milliseconds) {
    if (script_)
        script_->call(ScriptFunction::set_max_reload_time, std::span(&milliseconds, 1), false);
}

void UnitInstance::tick(uint32_t elapsed) {
    if (script_)
        (void)script_->tick(elapsed);
}

std::array<uint32_t, 3> UnitInstance::piece_box_center(uint32_t piece) const {
    if (!slot_.unit)
        return {};
    const std::array<uint32_t, 3> position = slot_.unit->position;
    int32_t low_x = 0;
    int32_t low_y = 0;
    int32_t low_z = 0;
    int32_t high_x = 0;
    int32_t high_y = 0;
    int32_t high_z = 0;
    if (piece < model_.pieces().size()) {
        // The piece is placed from the unit's own pieces and attitude, never
        // from the transforms a draw last left in the model instance. The box
        // grows from (0,0,0).
        const auto box = model_.piece_box(
            piece, {slot_.record.bank, std::bit_cast<int16_t>(slot_.yaw), slot_.record.pitch}, {}
        );
        low_x = box.low.x;
        low_y = box.low.y;
        low_z = box.low.z;
        high_x = box.high.x;
        high_y = box.high.y;
        high_z = box.high.z;
    }
    const auto centre = piece_query::box_center(
        low_x, low_y, low_z, high_x, high_y, high_z, position[0], position[1], position[2]
    );
    return {centre.x, centre.y, centre.z};
}

sim::model_runtime::RotationWords UnitInstance::piece_attitude(uint32_t piece) const {
    piece_query::Turns piece_turns{};
    if (piece == no_piece) {
        // In the hold the passenger banks by the carrier's piece count.
        // A model too large for a small block (34 bytes plus 54 per piece,
        // up to 1016) also turns the passenger by 117 angle units. The
        // pitch varies between runs, so keep the carrier's pitch.
        constexpr auto first_large_model = 19u;
        constexpr int16_t large_model_heading = 117;
        const auto count = model_.pieces().size();
        piece_turns.xy = static_cast<int16_t>(count);
        if (count >= first_large_model)
            piece_turns.xz = large_model_heading;
    } else {
        const auto& rotation = model_.piece_for_script_index(piece).rotation;
        piece_turns = {rotation.xy, rotation.xz, rotation.yz};
    }
    const piece_query::Turns unit_turns{
        static_cast<int16_t>(slot_.record.bank),
        static_cast<int16_t>(slot_.yaw),
        static_cast<int16_t>(slot_.record.pitch)
    };
    const auto sum = piece_query::piece_direction(piece_turns, unit_turns);
    return {sum.xy, sum.xz, sum.yz};
}

std::array<uint32_t, 3> UnitInstance::piece_world(uint32_t piece) const {
    if (!slot_.unit)
        return {};
    const std::array<uint32_t, 3> position = slot_.unit->position;
    piece_query::Vec3 local{};
    if (std::bit_cast<int32_t>(piece) >= 0 && piece < model_.pieces().size()) {
        const auto at = model_.attachment_position(
            piece, {slot_.record.bank, std::bit_cast<int16_t>(slot_.yaw), slot_.record.pitch}
        );
        local = {at.x, at.y, at.z};
    }
    const auto world = piece_query::world_point(local, position[0], position[1], position[2]);
    return {world.x, world.y, world.z};
}
} // namespace oa::sim::match_runtime
