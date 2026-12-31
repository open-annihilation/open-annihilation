// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/brains/seat_hooks.hpp"

#include "oa/sim/brains/detail/internal.hpp"
#include "lua.hpp"

namespace oa::sim::brains {
namespace {
int no_value(lua_State* state) {
    lua_pushnil(state);
    return 1;
}
} // namespace

SeatHooks unanswered_seat_hooks(void* context, const char* game) noexcept {
    SeatHooks hooks;
    hooks.context = context;
    hooks.head_order = no_value;
    hooks.background_order = no_value;
    hooks.orders = [](lua_State* state, uint16_t, bool) { return no_value(state); };
    hooks.reaches = [](lua_State* state, uint16_t, const oa::FixedVec3&, int) {
        return no_value(state);
    };
    hooks.say = [](void*, std::string_view, uint8_t, uint8_t) { return uint8_t{6}; };
    hooks.section = [](void*, const char*) {};
    hooks.set_tick = [](void*, uint32_t) {};
    hooks.release = [](Seat&) {};
    hooks.prints = [](Seat& seat) {
        if (seat.sandbox)
            seat.sandbox->drain_printed(nullptr, nullptr);
    };
    hooks.line = [](Seat&, std::string_view) {};
    hooks.instructions = [](Seat&) {};
    hooks.begin_turn = [](Seat&, uint32_t, bool) {};
    hooks.end_turn = [](Seat&) {};
    hooks.call = [](Seat&, const char*, const int64_t*, uint32_t) {};
    hooks.debug = [](Seat&, const char*, uint32_t) {};
    hooks.pause = hooks.debug;
    hooks.integer = [](Seat&, int64_t, int64_t, int64_t) {};
    hooks.floating = [](Seat&, uint64_t) {};
    hooks.order = [](Seat&, const PlayedOrder&) {};
    hooks.log = [](const Seat&) { return LogHooks{}; };
    hooks.stream_ready = [](const Seat&) { return false; };
    hooks.setup_draw = [](Seat&, uint32_t, uint32_t) {};
    hooks.game = game;
    hooks.unit_standing = [](void*, uint16_t, uint32_t) { return UnitStanding::absent; };
    hooks.unit_generation = [](void*, uint16_t) { return uint32_t{0}; };
    hooks.unit_field = [](void*, uint16_t, UnitField, UnitValue*) {};
    hooks.unit_place = [](void*, uint16_t, oa::FixedVec3*) { return false; };
    hooks.own_units = [](void*, uint16_t*, uint32_t) { return uint32_t{0}; };
    hooks.unit_count = [](void*) { return uint32_t{0}; };
    hooks.unit_changes = [](void*, UnitChanges*) { return false; };
    hooks.count_types = [](void*, uint32_t*, uint32_t) { return uint32_t{0}; };
    hooks.type_category = [](void*, uint16_t, uint32_t, std::string_view*) { return false; };
    hooks.unit_limit = [](void*, int32_t*) { return false; };
    hooks.match_tick = [](void*, uint32_t*) { return false; };
    hooks.player = [](void*, uint8_t, PlayerRow*) { return false; };
    hooks.allied = [](void*, uint8_t, uint8_t, bool*) { return false; };
    hooks.resources = [](void*, ResourceAmount*, int32_t) { return int32_t{0}; };
    hooks.knowledge = [](void*, Knowledge*) { return false; };
    hooks.builds_held_until = [](void*, uint32_t*) { return false; };
    hooks.squad_size = [](void*, uint32_t, uint32_t*) { return true; };
    hooks.squad_members = [](void*, uint32_t, bool, uint16_t*, uint32_t, uint32_t*) {
        return true;
    };
    hooks.set_squad = [](void*, uint16_t, uint32_t) { return false; };
    hooks.sightings = [](void*) { return SeenUnits{}; };
    hooks.sees_unit = [](void*, uint16_t, bool) { return false; };
    hooks.sees_point = [](void*, const oa::FixedVec3&) { return false; };
    hooks.nearest = [](void*, int32_t, int32_t, bool, bool, uint16_t*) { return false; };
    hooks.grid_size = [](void*) { return SightSize{}; };
    hooks.grid_cell = [](void*, std::size_t, bool) { return false; };
    hooks.keep_contacts = [](void*) {};
    hooks.contacts = [](void*) { return std::span<const uint8_t>{}; };
    hooks.contacts_tick = [](void*, uint32_t*) { return false; };
    hooks.enemy_contact = [](void*, uint16_t, uint8_t, ContactEntry*) { return false; };
    hooks.world_slots = [](void*) { return uint32_t{0}; };
    hooks.occupied = [](void*, uint16_t, int) { return false; };
    hooks.raw_sighting = [](void*, uint16_t, uint16_t*, oa::FixedVec3*) { return false; };
    hooks.can_build = [](void*, uint16_t, uint16_t) { return false; };
    hooks.activation_already = [](void*, uint16_t, bool) { return false; };
    hooks.play_order = [](void*, const PlayedOrder*) { return false; };
    hooks.write_stance = [](void*, uint16_t, int32_t, int32_t) { return false; };
    hooks.classic_stance = [](void*, bool granted) { return granted; };
    hooks.records_refusals = [](void*) { return false; };
    hooks.record_refusal = [](void*, const char*, uint16_t) {};
    hooks.map_size = [](void*, MapSize size) { return size; };
    hooks.map_field = [](lua_State* state, std::string_view) { return no_value(state); };
    hooks.map_method = [](std::string_view) -> SeatMethod { return nullptr; };
    hooks.grid = no_value;
    hooks.unit_set = no_value;
    hooks.site = no_value;
    hooks.place = no_value;
    hooks.definition_count = [](void*, DefinitionKind) { return uint32_t{}; };
    hooks.definition_name = [](void*, DefinitionKind, uint32_t) { return std::string_view{}; };
    hooks.definition_field = [](void*, DefinitionKind, uint16_t, std::string_view, FieldValue&) {
        return false;
    };
    hooks.weapon_damage = [](void*, uint16_t, uint16_t, int32_t&) { return false; };
    hooks.build_options = [](void*, uint16_t) { return BuildOptions{}; };
    hooks.strengths = [](void*, uint16_t) -> const uint8_t* { return nullptr; };
    return hooks;
}

} // namespace oa::sim::brains
